/**************************************************************************/
/*  fellow_shader_record.cpp                                              */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "fellow_shader_record.h"

#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "core/io/file_access.h"
#include "core/io/json.h"
#include "core/os/mutex.h"
#include "core/os/os.h"
#include "core/templates/hash_set.h"
#include "servers/rendering/fellow_settings.h"

namespace {

// The file's layout; a file of another layout is not read.
constexpr int SHADERS_FORMAT = 1;
// Seconds between the first new shader and the file's write (a scene's load is written once).
constexpr uint64_t SHADERS_WRITE_DELAY_USEC = 3000000;

struct ShaderState {
	String path;
	HashSet<String> codes; // the file's and this run's
	uint64_t dirty_since_usec = 0; // 0: nothing to write
};

Mutex shader_state_mutex;
ShaderState *shader_state = nullptr;
bool shader_state_finalized = false;

void _write_shaders() {
	Vector<String> sorted;
	for (const String &code : shader_state->codes) {
		sorted.push_back(code);
	}
	sorted.sort(); // (the same shaders give the same file)
	Array list;
	for (const String &code : sorted) {
		list.push_back(code);
	}
	Dictionary root;
	root["format"] = SHADERS_FORMAT;
	root["shaders"] = list;
	shader_state->dirty_since_usec = 0;

	Ref<FileAccess> f = FileAccess::open(shader_state->path, FileAccess::WRITE);
	if (f.is_null() && shader_state->path.begins_with("res://")) {
		// An exported game cannot write into its own files.
		const String fallback = "user://" + shader_state->path.get_file();
		WARN_PRINT(vformat("FellowEngine recorded shaders: cannot write \"%s\"; recording into \"%s\".", shader_state->path, fallback));
		shader_state->path = fallback;
		for (const String &code : FellowShaderRecord::load(fallback)) {
			shader_state->codes.insert(code); // (an earlier run's; written with the next new shader if not now)
			if (!sorted.has(code)) {
				list.push_back(code);
			}
		}
		f = FileAccess::open(fallback, FileAccess::WRITE);
	}
	if (f.is_null()) {
		ERR_PRINT(vformat("FellowEngine recorded shaders: cannot write \"%s\".", shader_state->path));
		return;
	}
	f->store_string(JSON::stringify(root, "\t", true));
}

} // namespace

String FellowShaderRecord::get_path(const String &p_pipelines_path) {
	return p_pipelines_path.is_empty() ? String() : p_pipelines_path.get_basename() + "_shaders.json";
}

Vector<String> FellowShaderRecord::load(const String &p_path) {
	Vector<String> codes;
	if (p_path.is_empty() || !FileAccess::exists(p_path)) {
		return codes;
	}
	const Variant parsed = JSON::parse_string(FileAccess::get_file_as_string(p_path));
	const Dictionary root = parsed.get_type() == Variant::DICTIONARY ? Dictionary(parsed) : Dictionary();
	const Variant list = root.get("shaders", Variant());
	if (int64_t(root.get("format", 0)) != SHADERS_FORMAT || list.get_type() != Variant::ARRAY) {
		WARN_PRINT(vformat("FellowEngine recorded shaders: \"%s\" is not a file of recorded shaders; not read.", p_path));
		return codes;
	}
	const Array shaders = list;
	for (const Variant &code : shaders) {
		if (code.get_type() == Variant::STRING && !String(code).is_empty()) {
			codes.push_back(code);
		}
	}
	return codes;
}

bool FellowShaderRecord::is_recording() {
	// Read once: the setting needs a restart. FELLOW_PIPELINES_RECORD overrides it, as for the pipelines.
	static const bool recording = []() {
		if (!Fellow::enabled() || Engine::get_singleton()->is_editor_hint() || Engine::get_singleton()->is_project_manager_hint()) {
			return false;
		}
		if (OS::get_singleton()->has_environment("FELLOW_PIPELINES_RECORD")) {
			return OS::get_singleton()->get_environment("FELLOW_PIPELINES_RECORD") == "1";
		}
		return bool(GLOBAL_GET("rendering/fellow/pipelines/record"));
	}();
	return recording;
}

void FellowShaderRecord::record(const String &p_code) {
	MutexLock lock(shader_state_mutex);
	if (shader_state_finalized) {
		return;
	}
	if (shader_state == nullptr) {
		String path = GLOBAL_GET("rendering/fellow/pipelines/path");
		if (OS::get_singleton()->has_environment("FELLOW_PIPELINES_PATH")) {
			path = OS::get_singleton()->get_environment("FELLOW_PIPELINES_PATH");
		}
		shader_state = memnew(ShaderState);
		shader_state->path = get_path(path);
		for (const String &code : load(shader_state->path)) {
			shader_state->codes.insert(code);
		}
	}
	if (shader_state->path.is_empty() || shader_state->codes.has(p_code)) {
		return;
	}
	shader_state->codes.insert(p_code);
	if (shader_state->dirty_since_usec == 0) {
		shader_state->dirty_since_usec = MAX(uint64_t(1), OS::get_singleton()->get_ticks_usec());
	}
}

void FellowShaderRecord::process() {
	if (!is_recording()) {
		return;
	}
	MutexLock lock(shader_state_mutex);
	if (shader_state != nullptr && shader_state->dirty_since_usec != 0 && OS::get_singleton()->get_ticks_usec() - shader_state->dirty_since_usec >= SHADERS_WRITE_DELAY_USEC) {
		_write_shaders();
	}
}

void FellowShaderRecord::finalize() {
	MutexLock lock(shader_state_mutex);
	shader_state_finalized = true;
	if (shader_state == nullptr) {
		return;
	}
	if (shader_state->dirty_since_usec != 0) {
		_write_shaders();
	}
	memdelete(shader_state);
	shader_state = nullptr;
}

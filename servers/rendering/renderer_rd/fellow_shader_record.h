/**************************************************************************/
/*  fellow_shader_record.h                                                */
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

#pragma once

#include "core/string/ustring.h"
#include "core/templates/vector.h"

// FellowEngine recorded shaders (decision 0623): Godot's shader baker bakes the shaders of the materials an export
// holds; those a game's scripts and nodes make while it runs it cannot see, and a player's first start compiles them
// from GLSL. A game run with rendering/fellow/pipelines/record on also writes the shading language code of every
// material shader it makes that its export has not baked, beside the recorded pipelines
// (res://fellow_pipelines_shaders.json); the next export with the baker on bakes them too.
class FellowShaderRecord {
public:
	// The file beside the recorded pipelines' (p_pipelines_path: rendering/fellow/pipelines/path).
	static String get_path(const String &p_pipelines_path);
	// The codes a file holds (empty without one; a warning when it cannot be read).
	static Vector<String> load(const String &p_path);

	static bool is_recording();
	// A shader made that the export has not baked (any thread).
	static void record(const String &p_code);
	// Every frame (the render thread): writes the file a few seconds after something new was recorded.
	static void process();
	// At the renderer's end: writes what is left.
	static void finalize();
};

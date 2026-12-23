/**************************************************************************/
/*  shader_rd.h                                                           */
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

#include "core/os/mutex.h"
#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"
#include "core/templates/rid_owner.h"
#include "servers/rendering/rendering_device.h"
#include "servers/rendering/rendering_server_types.h"

class StringBuilder;

class ShaderRD {
public:
	struct VariantDefine {
		int group = 0;
		CharString text;
		bool default_enabled = true;
		VariantDefine() {}
		VariantDefine(int p_group, const String &p_text, bool p_default_enabled) {
			group = p_group;
			default_enabled = p_default_enabled;
			text = p_text.utf8();
		}
	};

	typedef Pair<ShaderRD *, RID> ShaderVersionPair;
	typedef HashSet<ShaderVersionPair> ShaderVersionPairSet;

private:
	//versions
	CharString general_defines;
	Vector<VariantDefine> variant_defines;
	Vector<bool> variants_enabled;
	Vector<uint32_t> variant_to_group;
	HashMap<int, LocalVector<int>> group_to_variant_map;
	Vector<bool> group_enabled;

	Vector<RD::PipelineImmutableSampler> immutable_samplers;
	Vector<uint64_t> dynamic_buffers;

	struct FellowGroupClaims;

	struct Version {
		Mutex *mutex = nullptr;
		CharString uniforms;
		CharString vertex_globals;
		CharString compute_globals;
		CharString fragment_globals;
		CharString raygen_globals;
		CharString any_hit_globals;
		CharString closest_hit_globals;
		CharString miss_globals;
		CharString intersection_globals;
		HashMap<StringName, CharString> code_sections;
		Vector<CharString> custom_defines;
		Vector<WorkerThreadPool::GroupID> group_compilation_tasks;
		// FellowEngine (decision 0165): each compiling group's claims, shared with its tasks (nullptr when none).
		LocalVector<FellowGroupClaims *> fellow_claims;

		Vector<Vector<uint8_t>> variant_data;
		Vector<RID> variants;
		// FellowEngine (decision 0061): variants read from the shader cache whose shader is created when first asked for
		// (1; 2: being created by the background filling, milestone 68 — asked for meanwhile, made by the asking thread).
		LocalVector<uint8_t> fellow_lazy;
		uint32_t fellow_lazy_count = 0;
		RID fellow_rid; // its own RID (milestone 68: the background filling of its lazy variants)

		bool valid;
		bool dirty;
		bool initialize_needed;
		bool embedded;
	};

	struct CompileData {
		Version *version;
		int group = 0;
	};

	// FellowEngine (decision 0165): a group's variants claimed one by one, by the group's tasks or by the thread that waits
	// for the group, which compiles those not started yet itself instead of waiting for a worker thread: a thread that
	// waits holding the version's mutex no longer depends on a free worker (with every worker blocked on that mutex, or
	// the render thread one of two workers, the wait never ended). The same variants, compiled by other threads.
	struct FellowGroupClaims {
		CompileData data;
		uint32_t count = 0;
		std::atomic<uint8_t> *claimed = nullptr;
		SafeNumeric<uint32_t> done;
	};
	struct FellowReap {
		WorkerThreadPool::GroupID group;
		FellowGroupClaims *claims;
	};
	Mutex fellow_reap_mutex;
	LocalVector<FellowReap> fellow_reap;
	void _fellow_compile_claimed(uint32_t p_index, FellowGroupClaims *p_claims);
	void _fellow_reap(bool p_wait);

	// Vector will have the size of SHADER_STAGE_MAX and unused stages will have empty strings.
	void _compile_variant(uint32_t p_variant, CompileData p_data);

	// FellowEngine (decision 0061): a version's variants read from the shader cache, created on the worker threads.
	struct FellowCacheCreate {
		ShaderRD *shader = nullptr;
		Version *version = nullptr;
		const int *variant_ids = nullptr;
		const RID *placeholders = nullptr;
		RID *created = nullptr; // one per variant id in variant_ids
	};
	static void _fellow_create_cached_variant(void *p_data, uint32_t p_index);
	void _fellow_create_lazy(Version *p_version, int p_variant, bool p_background = false);
	// FellowEngine (milestone 68, decision 0176): the variants a cache load left lazy, created one by one on a worker
	// thread after it, so that a variant's first use (a material that appears when it rains) finds it made.
	void _fellow_fill_enqueue(Version *p_version);
	bool _fellow_fill_version(RID p_version);
	static void _fellow_fill_task(void *p_userdata);
	static void _fellow_free_shader(RID p_shader);
	static void _fellow_fill_forget(ShaderRD *p_shader);
	// FellowEngine (decision 0501, frame/lazy_shader_compile): on a shader cache miss, a variant asked for compiled alone
	// (claimed, or waited for if a task has it), the group's others left to its tasks; true if so (the caller returns the
	// variant), false when the setting is off, the group is not compiling, or this was its last (then ended).
	bool _fellow_compile_variant_only(Version *p_version, int p_group, int p_variant);
	static constexpr WorkerThreadPool::GroupID FELLOW_GROUP_DEFERRED = -1; // a group compiling whose tasks are not launched yet
	static void _fellow_claim_one(ShaderRD *p_shader, FellowGroupClaims *p_claims, uint32_t p_index);
	void _fellow_open_add(Version *p_version);
	static void _fellow_open_forget(ShaderRD *p_shader);

	void _initialize_version(Version *p_version);
	void _clear_version(Version *p_version);
	void _compile_version_start(Version *p_version, int p_group);
	void _compile_version_end(Version *p_version, int p_group, bool p_fellow_drop = false);
	void _compile_ensure_finished(Version *p_version, bool p_fellow_drop = false);
	void _allocate_placeholders(Version *p_version, int p_group);

	RID_Owner<Version, true> version_owner;
	Mutex versions_mutex;
	HashMap<RID, Mutex *> version_mutexes;

	struct StageTemplate {
		struct Chunk {
			enum Type {
				TYPE_VERSION_DEFINES,
				TYPE_MATERIAL_UNIFORMS,
				TYPE_VERTEX_GLOBALS,
				TYPE_FRAGMENT_GLOBALS,
				TYPE_COMPUTE_GLOBALS,
				TYPE_RAYGEN_GLOBALS,
				TYPE_ANY_HIT_GLOBALS,
				TYPE_CLOSEST_HIT_GLOBALS,
				TYPE_MISS_GLOBALS,
				TYPE_INTERSECTION_GLOBALS,
				TYPE_CODE,
				TYPE_TEXT
			};

			Type type;
			StringName code;
			CharString text;
		};
		LocalVector<Chunk> chunks;
	};

	RD::PipelineType pipeline_type = RD::PIPELINE_TYPE_RASTERIZATION;

	String name;

	CharString base_compute_defines;

	String base_sha256;
	LocalVector<String> group_sha256;
	// FellowEngine (decision 0171): the source given to setup() (static strings), for fellow_source_sha256().
	const char *fellow_source[3] = { nullptr, nullptr, nullptr };

	static inline ShaderVersionPairSet shader_versions_embedded_set;
	static inline Mutex shader_versions_embedded_set_mutex;

	static String shader_cache_user_dir;
	static String shader_cache_res_dir;
	static bool shader_cache_cleanup_on_start;
	static bool shader_cache_save_compressed;
	static bool shader_cache_save_compressed_zstd;
	static bool shader_cache_save_debug;
	bool shader_cache_user_dir_valid = false;
	bool shader_cache_res_dir_valid = false;

	enum StageType {
		STAGE_TYPE_VERTEX,
		STAGE_TYPE_FRAGMENT,
		STAGE_TYPE_COMPUTE,
		STAGE_TYPE_RAYGEN,
		STAGE_TYPE_ANY_HIT,
		STAGE_TYPE_CLOSEST_HIT,
		STAGE_TYPE_MISS,
		STAGE_TYPE_INTERSECTION,
		STAGE_TYPE_MAX,
	};

	StageTemplate stage_templates[STAGE_TYPE_MAX];

	void _build_variant_code(StringBuilder &p_builder, uint32_t p_variant, const Version *p_version, const StageTemplate &p_template);
	Vector<String> _build_variant_stage_sources(uint32_t p_variant, CompileData p_data);

	void _add_stage(const char *p_code, StageType p_stage_type);

	String _version_get_sha1(Version *p_version) const;
	String _get_cache_file_relative_path(Version *p_version, int p_group, const String &p_api_name);
	String _get_cache_file_path(Version *p_version, int p_group, const String &p_api_name, bool p_user_dir);
	bool _load_from_cache(Version *p_version, int p_group);
	void _save_to_cache(Version *p_version, int p_group);
	void _initialize_cache();
	void _version_set(Version *p_version, const HashMap<String, String> &p_code, const Vector<String> &p_custom_defines);

protected:
	ShaderRD();
	void setup(const char *p_vertex_code, const char *p_fragment_code, const char *p_compute_code, const char *p_name);
	void setup_raytracing(const char *p_raygen_code, const char *p_any_hit_code, const char *p_closest_hit_code, const char *p_miss_code, const char *p_intersection_code, const char *p_name);

public:
	RID version_create(bool p_embedded = true);

	void version_set_code(RID p_version, const HashMap<String, String> &p_code, const String &p_uniforms, const String &p_vertex_globals, const String &p_fragment_globals, const Vector<String> &p_custom_defines);
	void version_set_compute_code(RID p_version, const HashMap<String, String> &p_code, const String &p_uniforms, const String &p_compute_globals, const Vector<String> &p_custom_defines);
	void version_set_raytracing_code(RID p_version, const HashMap<String, String> &p_code, const String &p_uniforms, const String &p_raygen_globals, const String &p_any_hit_globals, const String &p_closest_hit_globals, const String &p_miss_globals, const String &p_intersection_globals, const Vector<String> &p_custom_defines);

	_FORCE_INLINE_ RID version_get_shader(RID p_version, int p_variant) {
		ERR_FAIL_INDEX_V(p_variant, variant_defines.size(), RID());
		ERR_FAIL_COND_V(!variants_enabled[p_variant], RID());

		Version *version = version_owner.get_or_null(p_version);
		ERR_FAIL_NULL_V(version, RID());

		MutexLock lock(*version->mutex);

		if (version->dirty) {
			_initialize_version(version);
			for (int i = 0; i < group_enabled.size(); i++) {
				if (!group_enabled[i]) {
					_allocate_placeholders(version, i);
					continue;
				}
				_compile_version_start(version, i);
			}
		}

		uint32_t group = variant_to_group[p_variant];
		if (version->group_compilation_tasks[group] != 0) {
			if (_fellow_compile_variant_only(version, group, p_variant)) {
				return version->variants[p_variant]; // FellowEngine (decision 0501): this variant alone
			}
			_compile_version_end(version, group);
		}

		if (!version->valid) {
			return RID();
		}

		if (unlikely(version->fellow_lazy_count > 0) && version->fellow_lazy[p_variant]) {
			_fellow_create_lazy(version, p_variant);
		}

		return version->variants[p_variant];
	}

	// FellowEngine (decision 0488): a variant's vertex input mask; a lazy variant not made yet (decision 0061) is not made
	// for it (its mask read from its bytecode), so that it is made by the first pipeline compilation that needs it, on a
	// worker thread, not by the render thread asking for the mask.
	uint64_t fellow_version_get_vertex_input_mask(RID p_version, int p_variant);

	bool version_is_valid(RID p_version);

	bool version_free(RID p_version);

	// Enable/disable variants for things that you know won't be used at engine initialization time .
	void set_variant_enabled(int p_variant, bool p_enabled);
	bool is_variant_enabled(int p_variant) const;
	int64_t get_variant_count() const;
	int get_variant_to_group(int p_variant) const;

	// Enable/disable groups for things that might be enabled at run time.
	void enable_group(int p_group);
	bool is_group_enabled(int p_group) const;
	int64_t get_group_count() const;
	const LocalVector<int> &get_group_to_variants(int p_group) const;

	const String &get_name() const;

	const Vector<uint64_t> &get_dynamic_buffers() const;

	static void shaders_embedded_set_lock();
	static const ShaderVersionPairSet &shaders_embedded_set_get();
	static void shaders_embedded_set_unlock();

	static void set_shader_cache_user_dir(const String &p_dir);
	static void fellow_finalize(); // FellowEngine (decision 0061): releases the helpers of the parallel cache loads
	// FellowEngine (decision 0501): the groups left compiling whose variants are all done ended (saved to the shader cache,
	// their versions valid). Once a frame (RendererCompositorRD::begin_frame()), on the render thread.
	static void fellow_end_open_groups();
	// FellowEngine (decision 0169): starts a version's compilation (or its read from the shader cache) without waiting
	// for it, for an effect made ahead of its first use; version_get_shader() then waits only for what is not done.
	void fellow_version_compile_start(RID p_version);
	// FellowEngine (decision 0171): a hash of the shader's source and of the defines given to initialize(), without the
	// engine's version (base_sha256 has it): the same as long as neither changes.
	String fellow_source_sha256(const String &p_defines) const;
	static const String &get_shader_cache_user_dir();
	static void set_shader_cache_res_dir(const String &p_dir);
	static const String &get_shader_cache_res_dir();
	static void set_shader_cache_save_compressed(bool p_enable);
	static void set_shader_cache_save_compressed_zstd(bool p_enable);
	static void set_shader_cache_save_debug(bool p_enable);

	static Vector<RD::ShaderStageSPIRVData> compile_stages(const Vector<String> &p_stage_sources, const Vector<uint64_t> &p_dynamic_buffers);
	static PackedByteArray save_shader_cache_bytes(const LocalVector<int> &p_variants, const Vector<Vector<uint8_t>> &p_variant_data);

	Vector<String> version_build_variant_stage_sources(RID p_version, int p_variant);
	RenderingServerTypes::ShaderNativeSourceCode version_get_native_source_code(RID p_version);
	String version_get_cache_file_relative_path(RID p_version, int p_group, const String &p_api_name);
	bool fellow_version_is_baked(RID p_version); // decision 0622

	struct DynamicBuffer {
		static uint64_t encode(uint32_t p_set_id, uint32_t p_binding) {
			return uint64_t(p_set_id) << 32ul | uint64_t(p_binding);
		}
	};

	// Dynamic Buffers specifies Which buffers will be persistent/dynamic when used.
	// See DynamicBuffer::encode. We need this argument because SPIR-V does not distinguish between a
	// uniform buffer and a dynamic uniform buffer. At shader level they're the same thing, but the PSO
	// is created slightly differently and they're bound differently.
	// On D3D12 the Root Layout is also different.
	void initialize(const Vector<String> &p_variant_defines, const String &p_general_defines = "", const Vector<RD::PipelineImmutableSampler> &p_immutable_samplers = Vector<RD::PipelineImmutableSampler>(), const Vector<uint64_t> &p_dynamic_buffers = Vector<uint64_t>());
	void initialize(const Vector<VariantDefine> &p_variant_defines, const String &p_general_defines = "", const Vector<RD::PipelineImmutableSampler> &p_immutable_samplers = Vector<RD::PipelineImmutableSampler>(), const Vector<uint64_t> &p_dynamic_buffers = Vector<uint64_t>());

	virtual ~ShaderRD();
};

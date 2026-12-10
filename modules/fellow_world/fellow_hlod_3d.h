/**************************************************************************/
/*  fellow_hlod_3d.h                                                      */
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

#include "scene/3d/node_3d.h"
#include "scene/resources/mesh.h"

class FellowImpostorBaker;
class GeometryInstance3D;
class MeshInstance3D;
class MultiMeshInstance3D;

// FellowEngine automatic HLOD (docs/decisions/0122-hlod.md): beyond a distance, the static meshes under this node are
// replaced by proxies, through Godot's visibility ranges and visibility parents:
// * meshes repeated many times (the same mesh and materials) by one MultiMesh per kind, whose instances the GPU culls
//   one by one (MultiMesh culling, decision 0034) and draws only from the distance on, each mesh node to it: few draws
//   for any number of far objects, switching object by object;
// * the others merged, per cell of a grid and per material, into proxy meshes with generated detail levels that
//   replace their cell's meshes beyond the distance (the proxy is their visibility parent).
class FellowHLOD3D : public Node3D {
	GDCLASS(FellowHLOD3D, Node3D);

public:
	enum ShadowMode {
		SHADOW_MODE_FOLLOW_CAMERA, // stock visibility dependencies in the shadow passes too (merged proxies only)
		SHADOW_MODE_PER_CASCADE, // directional cascades starting beyond the distance draw the proxies, the others the meshes
	};

private:
	real_t distance = 100.0;
	real_t margin = 5.0;
	bool fade = false; // decision 0256: the merged proxies' members fade over the margin instead of switching
	real_t cell_size = 50.0;
	int min_meshes = 4;
	int instance_threshold = 32;
	bool instancing = true;
	real_t impostor_distance = 0.0;
	int impostor_frames = 8;
	int impostor_resolution = 128;
	int impostor_min_triangles = 2000;
	bool lods = true;
	bool build_on_ready = true;
	ShadowMode shadow_mode = SHADOW_MODE_PER_CASCADE;

	struct Member {
		ObjectID id;
		bool instanced = false; // an instanced proxy's member (its own visibility range) or a merged one's (its parent)
		NodePath old_parent;
		float old_range_end = 0.0f;
		float old_range_end_margin = 0.0f;
		int old_fade_mode = 0; // decision 0257: an instanced proxy's member fading by itself with fade
	};
	LocalVector<Member> members;
	LocalVector<GeometryInstance3D *> merged_proxies;
	// An instanced proxy (a MultiMesh of the node's repeated meshes), or a MultiMeshInstance3D below the node standing
	// in for itself up to its impostors; with impostors beyond impostor_distance once baked.
	struct Instanced {
		MultiMeshInstance3D *proxy = nullptr;
		ObjectID original; // a MultiMeshInstance3D below the node (impostors only)
		MultiMeshInstance3D *impostor = nullptr;
	};
	LocalVector<Instanced> instanced;
	FellowImpostorBaker *baker = nullptr;
	uint32_t generation = 0; // builds: a bake finishing after a later build or clear is dropped
	// Decision 0253: impostors baked into files (bake_impostors()), by their mesh's and material's files and the
	// impostors' frames and resolution; a build takes them instead of baking.
	Dictionary baked_impostors;
	int impostors_pending = 0;
	int impostors_saved = 0;
	String _impostor_key(const Ref<Mesh> &p_mesh, const Ref<Material> &p_override) const;
	// Decision 0254: merged proxies baked into files (bake_merged_proxies()), by a signature of their cell's members;
	// a build takes them instead of merging.
	Dictionary baked_merged;
	String merged_bake_directory; // while bake_merged_proxies() builds
	int merged_saved = 0;
	void _impostor_saved(const Ref<ArrayMesh> &p_quad, const String &p_key, const String &p_path);
	Dictionary build_info;
	bool built = false;
	bool build_queued = false;

	void _queue_build();
	void _deferred_build();
	void _apply_roles();
	void _apply_member_fades(); // decision 0257
	void _impostor_baked(const Ref<ArrayMesh> &p_quad, uint32_t p_generation, uint32_t p_index);

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	PackedStringArray get_configuration_warnings() const override; // milestone 383
	void set_distance(real_t p_distance);
	real_t get_distance() const;
	void set_margin(real_t p_margin);
	real_t get_margin() const;
	void set_fade(bool p_fade);
	bool get_fade() const;
	void set_cell_size(real_t p_size);
	real_t get_cell_size() const;
	void set_min_meshes(int p_count);
	int get_min_meshes() const;
	void set_instancing(bool p_enable);
	bool get_instancing() const;
	void set_instance_threshold(int p_count);
	int get_instance_threshold() const;
	void set_impostor_distance(real_t p_distance);
	real_t get_impostor_distance() const;
	void set_impostor_frames(int p_frames);
	int get_impostor_frames() const;
	void set_impostor_resolution(int p_resolution);
	int get_impostor_resolution() const;
	void set_impostor_min_triangles(int p_count);
	int get_impostor_min_triangles() const;
	bool is_baking() const;
	void set_generate_lods(bool p_enable);
	bool get_generate_lods() const;
	void set_build_on_ready(bool p_enable);
	bool get_build_on_ready() const;
	void set_shadow_mode(ShadowMode p_mode);
	ShadowMode get_shadow_mode() const;

	void build();
	void clear();
	void set_impostors(const Dictionary &p_impostors);
	Dictionary get_impostors() const;
	int bake_impostors(const String &p_directory);
	void set_merged_proxies(const Dictionary &p_merged);
	Dictionary get_merged_proxies() const;
	int bake_merged_proxies(const String &p_directory);
	bool is_built() const { return built; }
	Dictionary get_build_info() const { return build_info; }

	~FellowHLOD3D();
};

VARIANT_ENUM_CAST(FellowHLOD3D::ShadowMode);

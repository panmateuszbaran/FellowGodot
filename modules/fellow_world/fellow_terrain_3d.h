/**************************************************************************/
/*  fellow_terrain_3d.h                                                   */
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

#include "fellow_terrain_vt.h"

#include "core/io/image.h"
#include "core/io/resource.h"
#include "core/object/worker_thread_pool.h"
#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"
#include "scene/3d/node_3d.h"
#include "scene/resources/image_texture.h"
#include "scene/resources/material.h"
#include "scene/resources/mesh.h"

class Camera3D;
class FellowImpostorBaker;

// One material of a FellowTerrain3D: its textures and how they tile (docs/decisions/0158-terrain.md).
class FellowTerrainLayer : public Resource {
	GDCLASS(FellowTerrainLayer, Resource);

	Ref<Texture2D> albedo_texture;
	Color albedo_color = Color(1, 1, 1);
	bool height_in_albedo_alpha = false;
	Ref<Texture2D> normal_texture;
	float normal_strength = 1.0f;
	float roughness = 0.9f;
	float texture_size = 4.0f; // metres a texture repeat covers
	int surface = 10; // milestone 181: what a foot stands on here (a FellowFootsteps3D::Ground; dirt)
	bool triplanar = false;

protected:
	static void _bind_methods();

public:
	void set_albedo_texture(const Ref<Texture2D> &p_texture);
	Ref<Texture2D> get_albedo_texture() const { return albedo_texture; }
	void set_albedo_color(const Color &p_color);
	Color get_albedo_color() const { return albedo_color; }
	void set_height_in_albedo_alpha(bool p_enable);
	bool is_height_in_albedo_alpha() const { return height_in_albedo_alpha; }
	void set_normal_texture(const Ref<Texture2D> &p_texture);
	Ref<Texture2D> get_normal_texture() const { return normal_texture; }
	void set_normal_strength(float p_strength);
	float get_normal_strength() const { return normal_strength; }
	void set_roughness(float p_roughness);
	float get_roughness() const { return roughness; }
	void set_surface(int p_surface) { surface = CLAMP(p_surface, 0, 12); }
	int get_surface() const { return surface; }
	void set_texture_size(float p_metres);
	float get_texture_size() const { return texture_size; }
	void set_triplanar(bool p_enable);
	bool is_triplanar() const { return triplanar; }
};

// A kind of plant or rock a FellowTerrain3D scatters over one of its layers (docs/decisions/0159-terrain-foliage.md).
class FellowTerrainFoliage : public Resource {
	GDCLASS(FellowTerrainFoliage, Resource);

	Ref<Mesh> mesh;
	int layer = 0;
	float density = 1.0f; // instances per square metre where the layer's weight is 1
	float min_weight = 0.3f;
	float range = 100.0f;
	float cell_size = 0.0f; // 0: a quarter of the range, 8-256 m
	float slope_min = 0.0f; // degrees
	float slope_max = 90.0f;
	float height_min = -100000.0f;
	float height_max = 100000.0f;
	float scale_min = 0.8f;
	float scale_max = 1.2f;
	bool random_yaw = true;
	float align_to_normal = 0.0f;
	float sink = 0.0f; // metres below the ground (at scale 1)
	bool cast_shadows = true;
	int seed = 0;
	float fade_distance = 0.0f; // metres before the range's end over which the instances shrink out (decision 0172)
	Ref<Mesh> impostor; // a baked impostor (FellowTerrain3D.bake_foliage_impostors()), drawn from impostor_distance on
	float impostor_distance = 0.0f;
	float impostor_fade = 0.0f; // decision 0257: metres on each side of impostor_distance over which the two are dithered
	// Decision 0422: within strand_range of the camera each instance is a tuft of grass blades drawn by FellowStrands (the
	// mesh casting the shadows there), Forward+ only.
	float strand_range = 0.0f;
	int strand_blades = 32;
	float strand_height = 0.35f; // m at scale 1
	float strand_spread = 0.15f; // m: the tuft's radius at scale 1
	float strand_width = 4.0f; // mm at the root (the tip a third of it)
	float strand_lean = 0.35f;
	float strand_bend = 0.3f; // decision 0423: how far the blades bend in FellowEngine's wind (as WIND_BEND)
	Color strand_root_color = Color(0.06, 0.13, 0.035);
	Color strand_tip_color = Color(0.42, 0.52, 0.18);

protected:
	static void _bind_methods();

public:
	void set_mesh(const Ref<Mesh> &p_mesh);
	Ref<Mesh> get_mesh() const { return mesh; }
	void set_layer(int p_layer);
	int get_layer() const { return layer; }
	void set_density(float p_density);
	float get_density() const { return density; }
	void set_min_weight(float p_weight);
	float get_min_weight() const { return min_weight; }
	void set_range(float p_range);
	float get_range() const { return range; }
	void set_cell_size(float p_size);
	float get_cell_size() const { return cell_size; }
	float get_effective_cell_size() const { return cell_size > 0.0f ? cell_size : CLAMP(range * 0.25f, 8.0f, 256.0f); }
	void set_slope_min(float p_degrees);
	float get_slope_min() const { return slope_min; }
	void set_slope_max(float p_degrees);
	float get_slope_max() const { return slope_max; }
	void set_height_min(float p_height);
	float get_height_min() const { return height_min; }
	void set_height_max(float p_height);
	float get_height_max() const { return height_max; }
	void set_scale_min(float p_scale);
	float get_scale_min() const { return scale_min; }
	void set_scale_max(float p_scale);
	float get_scale_max() const { return scale_max; }
	void set_random_yaw(bool p_enable);
	bool is_random_yaw() const { return random_yaw; }
	void set_align_to_normal(float p_amount);
	float get_align_to_normal() const { return align_to_normal; }
	void set_sink(float p_metres);
	float get_sink() const { return sink; }
	void set_cast_shadows(bool p_enable);
	bool is_casting_shadows() const { return cast_shadows; }
	void set_seed(int p_seed);
	int get_seed() const { return seed; }
	void set_fade_distance(float p_metres);
	float get_fade_distance() const { return fade_distance; }
	void set_impostor(const Ref<Mesh> &p_mesh);
	Ref<Mesh> get_impostor() const { return impostor; }
	void set_impostor_distance(float p_metres);
	float get_impostor_distance() const { return impostor_distance; }
	void set_impostor_fade(float p_metres);
	float get_impostor_fade() const { return impostor_fade; }
	void set_strand_range(float p_metres);
	float get_strand_range() const { return strand_range; }
	void set_strand_blades(int p_blades);
	int get_strand_blades() const { return strand_blades; }
	void set_strand_height(float p_metres);
	float get_strand_height() const { return strand_height; }
	void set_strand_spread(float p_metres);
	float get_strand_spread() const { return strand_spread; }
	void set_strand_width(float p_mm);
	float get_strand_width() const { return strand_width; }
	void set_strand_lean(float p_lean);
	float get_strand_lean() const { return strand_lean; }
	void set_strand_bend(float p_bend);
	float get_strand_bend() const { return strand_bend; }
	void set_strand_root_color(const Color &p_color);
	Color get_strand_root_color() const { return strand_root_color; }
	void set_strand_tip_color(const Color &p_color);
	Color get_strand_tip_color() const { return strand_tip_color; }
};

// FellowEngine terrain (docs/decisions/0158-terrain.md): a height field drawn with continuous distance-dependent levels
// of detail (CDLOD: a quadtree of square patches whose vertices morph to the next coarser grid before it takes over, so
// neighbouring levels meet without cracks or popping), up to 9 materials blended by two splat maps and their heights,
// collision through height-map shapes, and height, normal and material queries for gameplay.
//
// The heights are an Image (FORMAT_RF, metres; one texel a vertex, `vertex_spacing` metres apart). The patches are the
// instances of one MultiMesh (one draw a pass; FellowEngine's MultiMesh culling culls them one by one): written into a
// second MultiMesh, hidden, when the selection changes and shown three frames later, so that the motion vectors of a
// patch always come from its own transforms (TAA and FSR see a static ground).
class FellowTerrain3D : public Node3D {
	GDCLASS(FellowTerrain3D, Node3D);

public:
	static void fellow_bake_shader_codes(Vector<String> &r_codes); // milestone 61: the terrain's code
	static constexpr int MAX_LAYERS = 9;
	static constexpr int MAX_LEVELS = 16;

	enum SculptMode {
		SCULPT_RAISE, // up by the strength in metres at the brush's centre
		SCULPT_LOWER,
		SCULPT_SMOOTH, // towards the neighbours' mean, by the strength (0..1)
		SCULPT_FLATTEN, // towards the target height, by the strength (0..1)
	};

	enum DebugView {
		DEBUG_VIEW_OFF,
		DEBUG_VIEW_LEVELS, // the ground coloured by its level of detail, blended as it morphs to the next
		DEBUG_VIEW_VIRTUAL_TEXTURE, // milestone 70: the virtual texture's pages drawn, coloured by mip
	};

private:
	Ref<Image> heightmap;
	Ref<Image> splat_map;
	Ref<Image> splat_map_2;
	Ref<Image> hole_map; // decision 0172: a texel above half is a hole at that vertex (the triangles touching it)
	TypedArray<FellowTerrainLayer> layers;
	float vertex_spacing = 1.0f;
	int patch_size = 16; // quads along a patch's side
	float lod_distance = 0.0f; // the finest level's range (0: three times its node's size)
	float morph_ratio = 0.7f;
	float height_blend = 0.3f;
	float macro_variation = 0.15f;
	bool cast_shadows = true;
	uint32_t render_layer_mask = 1;
	DebugView debug_view = DEBUG_VIEW_OFF;
	bool collision_enabled = true;
	uint32_t collision_layer = 1;
	uint32_t collision_mask = 1;
	int collision_region_size = 256;
	// Decision 0173: a region of a larger terrain (the terrains of a group are tiles of one height field, loaded with
	// the world's cells): their shared edges drawn from the exact heights, their edge normals from the neighbours'
	// heights, edits carried across, foliage scattered on the group's grid.
	StringName region_group;
	static HashMap<StringName, LocalVector<FellowTerrain3D *>> region_groups;
	bool region_registered = false;
	bool region_forwarding = false;
	FellowTerrain3D *_region_neighbor(int p_dx, int p_dz) const;
	// The eight neighbours and the transforms from this map's space into theirs, found once (each lookup walks the
	// group's regions: done for every texel of the borders it cost milliseconds per region entering a large world).
	struct RegionNeighbors {
		const FellowTerrain3D *n[3][3] = {};
		Transform3D to[3][3];
	};
	void _region_neighbors(RegionNeighbors &r_nb) const;
	float _region_height(int p_x, int p_z, const RegionNeighbors &p_nb) const; // a texel of this map or, beyond its edges, of a neighbour's
	void _region_register();
	void _region_unregister();
	void _region_neighbors_changed(int p_dx = 0, int p_dz = 0);
	void _refresh_border_normals(int p_dx = 0, int p_dz = 0); // all four borders, or the one facing (p_dx, p_dz)
	template <typename F>
	void _region_each_touched(const Vector3 &p_global, float p_radius, F p_edit);
	void _sync_region_edges(const Vector3 &p_global, float p_radius);
	Vector2 _region_global_xz(int p_x, int p_z) const;

	// CPU copies.
	int map_w = 0;
	int map_h = 0;
	LocalVector<float> heights; // map_w * map_h
	float height_min = 0.0f;
	float height_max = 0.0f;
	LocalVector<LocalVector<Vector2>> minmax; // per block level k (blocks of patch_size << k texels): (min, max)
	LocalVector<Vector2i> minmax_size;
	int top_level = 0;
	// Holes (decision 0172): per vertex (empty without a hole map), and per block level as minmax: 1 where a block's
	// triangles touch a hole (its patches are drawn with the material that discards them).
	LocalVector<uint8_t> holes;
	LocalVector<LocalVector<uint8_t>> hole_blocks;
	int hole_count = 0;
	float ranges[MAX_LEVELS] = {};

	// Rendering.
	Ref<ImageTexture> height_texture;
	Ref<Image> height_image; // the textures' images (with their mips), kept for edits of a region
	Ref<Image> normal_image;
	Ref<Image> splat_image[2];
	Rect2i edit_heights; // edited since the frame's start: textures and collision shapes to update at its end
	bool edit_splat[2] = {};
	Rect2i edit_splat_rect[2]; // the splat maps' texels edited since the frame's start
	bool edit_flush_queued = false;
	uint64_t edit_flush_usec = 0; // the last update at a frame's end
	Ref<ImageTexture> normal_texture;
	Ref<ImageTexture> splat_texture;
	Ref<ImageTexture> splat_texture_2;
	Ref<ArrayMesh> patch_mesh;
	Ref<ShaderMaterial> material;
	Ref<ShaderMaterial> hole_material; // the same with holes discarded, for the patches over them
	Ref<Image> hole_image;
	Ref<ImageTexture> hole_texture;
	Rect2i edit_holes; // the hole map's texels edited since the frame's start
	bool data_dirty = true;
	bool material_dirty = true;

	struct Patch {
		int32_t x = 0; // block coordinates at the patch's level
		int32_t z = 0;
		int32_t level = 0;
		bool operator==(const Patch &p_other) const { return x == p_other.x && z == p_other.z && level == p_other.level; }
	};
	// The patches: two MultiMeshes, one shown, the other written when the selection changes and shown three drawn
	// frames later.
	struct LodSet {
		RID multimesh[2];
		RID instance[2];
		int capacity[2] = { 0, 0 };
		// The patches over holes, drawn with hole_material (made with the hole map).
		RID hole_multimesh[2];
		RID hole_instance[2];
		int hole_capacity[2] = { 0, 0 };
		int hole_patches[2] = { 0, 0 };
		int shown = -1;
		int pending = -1;
		uint64_t pending_frame = 0;
		Vector3 selected_camera;
		bool selection_valid = false;
		LocalVector<Patch> patches[2];
	};
	LodSet set;
	LocalVector<Patch> scratch;
	LocalVector<float> buffer;

	// Collision.
	RID body;
	LocalVector<RID> shapes;

	// Foliage (decision 0159): per kind, cells around the camera, each a MultiMesh made once on a worker thread.
	TypedArray<FellowTerrainFoliage> foliage;
	int foliage_cells_per_frame = 8;
	float dither_alpha = 1.0f; // decision 0258: the share of its pixels the terrain keeps (a streamed region crossing over)
	bool dither_other = false;
	struct FoliageKind {
		RID mesh;
		int layer = 0;
		float density = 1.0f;
		float min_weight = 0.3f;
		float range = 100.0f;
		float cell = 25.0f;
		float cos_slope_min = 1.0f; // the normal's y at the smallest slope
		float cos_slope_max = 0.0f;
		float height_min = -100000.0f;
		float height_max = 100000.0f;
		float scale_min = 0.8f;
		float scale_max = 1.2f;
		bool random_yaw = true;
		float align = 0.0f;
		float sink = 0.0f;
		bool shadows = true;
		uint32_t seed = 0;
		float fade = 0.0f;
		RID impostor; // the impostor's quad mesh (its range from impostor_distance)
		float impostor_distance = 0.0f;
		float impostor_fade = 0.0f; // decision 0257
		// Decision 0422: the blades within strand_range (0: none).
		float strand_range = 0.0f;
		float strand_band = 0.0f; // the band before strand_range over which the blades thin out and the meshes come in
		int strand_blades = 12;
		float strand_height = 0.35f;
		float strand_spread = 0.1f;
		float strand_width = 0.003f; // m
		float strand_lean = 0.35f;
		float strand_bend = 0.3f;
		Color strand_root_color; // linear
		Color strand_tip_color;
		// Milestone 429 (decision 0587): on Compatibility the blades are a MultiMesh of tufts, this mesh of the kind's
		// blades with this material (foliage_blade_refs holds them).
		RID blade_mesh;
		RID blade_material;
	};
	LocalVector<FoliageKind> foliage_kinds;
	LocalVector<Ref<Resource>> foliage_blade_refs;
	struct FoliageCell {
		int kind = 0;
		int cx = 0;
		int cz = 0;
		WorkerThreadPool::TaskID task = WorkerThreadPool::INVALID_TASK_ID;
		Vector<float> buffer; // written by the task
		int count = 0;
		bool ready = false;
		uint64_t seen = 0;
		RID multimesh;
		RID instance;
		RID impostor_multimesh;
		RID impostor_instance;
		uint32_t strands_id = 0; // decision 0422: its FellowStrands grass set (0: none)
		RID strand_shadow_instance; // its meshes casting the shadows within the blades' range
		RID blade_multimesh; // milestone 429: its blades on Compatibility (its tufts)
		RID blade_instance;
		// What its task reads, copied for it on the main thread when it starts (decision 0160): the terrain's edits and
		// rebuilds never race it, and nothing waits for it.
		FoliageKind k;
		int map_w = 0;
		int map_h = 0;
		float spacing = 1.0f;
		Rect2i heights_rect; // in the heightmap's texels
		LocalVector<float> heights; // NaN at holes
		Vector2i grid_offset; // a region's cells on its group's grid (decision 0173)
		Vector2i splat_size[2];
		Rect2i splat_rect[2]; // in the splat maps' texels
		LocalVector<uint8_t> splat[2];
	};
	HashMap<uint64_t, FoliageCell *> foliage_cells;
	// Cells dropped while their task was still to run: freed once it has (the main thread never waits for one: a
	// wait may run other queued work on it, a pipeline's compilation among them).
	LocalVector<FoliageCell *> foliage_retired;
	// A hidden instance of each kind's mesh from the start: its pipelines compile when the terrain is set up, not when
	// the kind's first cell appears.
	LocalVector<RID> foliage_warm;
	LocalVector<uint8_t> splat_cpu[2]; // RGBA8 copies of the splat maps (the queries; the foliage cells' copies)
	Vector2i splat_cpu_size[2];
	bool foliage_dirty = true;
	uint64_t foliage_frame = 0;
	int foliage_instances = 0;
	int foliage_impostor_instances = 0;

	// Baking the foliage's impostors (decision 0172): one kind after another, saved as resources.
	FellowImpostorBaker *impostor_baker = nullptr;
	int impostor_bakes_pending = 0;
	PackedStringArray impostor_bake_paths;
	void _foliage_impostor_baked(const Ref<ArrayMesh> &p_quad, int p_kind, const String &p_path);

	void _foliage_changed();
	void _update_foliage_kinds();
	void _clear_foliage(bool p_wait);
	void _copy_foliage_data(FoliageCell *p_cell) const;
	void _process_foliage(const Vector3 &p_camera);
	void _make_foliage_cell_visible(FoliageCell *p_cell);
	void _make_foliage_cell_strands(FoliageCell *p_cell, const FoliageKind &p_kind); // decision 0422
	static void _rt_strands_set(uint32_t p_id, PackedByteArray p_tufts, PackedByteArray p_params, AABB p_aabb, uint32_t p_layers);
	static void _rt_strands_visible(uint32_t p_id, bool p_visible, uint32_t p_layers);
	static void _rt_strands_free(uint32_t p_id);

	void _free_foliage_cell(FoliageCell *p_cell);
	static void _generate_foliage_cell(void *p_cell);
	static float _cell_height(const FoliageCell &p_cell, float p_x, float p_z);
	static float _cell_weight(const FoliageCell &p_cell, int p_layer, float p_x, float p_z);
	float _layer_weight_local(int p_layer, float p_x, float p_z) const;

	// The virtual texture (milestone 70, decision 0178): the material baked into pages and drawn from them.
	bool virtual_texture = false;
	float virtual_texture_texels_per_meter = 64.0f;
	float virtual_texture_lod_bias = 0.0f;
	FellowTerrainVT *vt = nullptr;
	LocalVector<FellowTerrainVT::Job> vt_jobs;
	Vector2 vt_world_offset;
	bool _vt_active() const { return vt != nullptr && vt->is_configured(); }
	// virtual_texture, or every terrain's (rendering/fellow/terrain/virtual_texture_all, milestone 71).
	bool _vt_wanted() const;
	void _vt_setup(bool p_update_material = true);
	void _vt_free();
	void _process_vt(Camera3D *p_camera);
	void _vt_invalidate_texels(const Rect2i &p_texels, const Vector2i &p_map_size);
	void _vt_bake_params(FellowTerrainVT::BakeParams &r_params) const;
	void _layer_arrays(PackedColorArray &r_colors, PackedVector4Array &r_params, PackedVector4Array &r_flags) const;

	// Statistics.
	uint64_t selections = 0;
	uint64_t swaps = 0;
	uint64_t last_select_usec = 0;
	uint64_t process_usec_total = 0; // the main thread's time in the terrain's frames (levels and foliage)
	uint64_t process_frames = 0;
	uint64_t process_usec_max = 0;
	uint64_t process_usec_last = 0;
	uint64_t enter_usec = 0; // the main thread's time entering the world (its data built, decision 0173)

	void _rebuild_data();
	void _build_splat(int p_map);
	void _build_holes();
	void _build_hole_blocks();
	void _update_hole_blocks(const Rect2i &p_rect);
	void _update_holes_region(const Rect2i &p_rect);
	bool _make_hole_map_editable();
	void _holes_changed(const Rect2i &p_rect, bool p_rebuilt);
	bool _patch_has_holes(const Patch &p_patch) const;
	void _create_hole_instances();
	void _free_hole_instances();
	bool _is_hole_triangle(float p_fx, float p_fz) const;
	void _set_material_parameter(const StringName &p_name, const Variant &p_value);
	void _update_heights_region(const Rect2i &p_rect);
	void _update_splat_region(int p_map, const Rect2i &p_rect);
	void _drop_foliage_in(const Rect2 &p_local);
	void _make_heightmap_editable();
	void _queue_edit_flush();
	void _flush_edits();
	void _upload_texture(const Ref<ImageTexture> &p_texture, const Ref<Image> &p_image, const Rect2i &p_rect);
	Rect2i _brush_texels(const Vector3 &p_global, float p_radius, Vector2 &r_centre, float &r_radius) const;
	void _ensure_data() const;
	void _build_minmax();
	void _build_normals(Ref<Image> &r_normals) const;
	void _build_mesh();
	void _update_material();
	uint32_t _sampled_layer_textures() const; // milestone 392: the layers' textures the shader declares
	void _update_collision();
	Dictionary _collision_region_data(int p_x0, int p_z0, int p_w, int p_d) const;
	void _free_collision();
	void _create_instances();
	void _free_instances();
	void _update_instance_settings();
	void _update_transforms();
	void _process_lod();
	Camera3D *_find_camera() const;
	bool _select_node(int p_level, int p_x, int p_z, const Vector3 &p_camera, LocalVector<Patch> &r_out) const;
	void _select(const Vector3 &p_camera, LocalVector<Patch> &r_out) const;
	void _write_patches(int p_which, const LocalVector<Patch> &p_patches, const Vector3 &p_camera);
	AABB _node_box(int p_level, int p_x, int p_z) const;
	void _layer_changed();
	float _height_local(float p_x, float p_z) const;
	float _node_size(int p_level) const { return float(patch_size << (p_level + 1)) * vertex_spacing; }

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_heightmap(const Ref<Image> &p_image);
	Ref<Image> get_heightmap() const { return heightmap; }
	void set_splat_map(const Ref<Image> &p_image);
	Ref<Image> get_splat_map() const { return splat_map; }
	void set_splat_map_2(const Ref<Image> &p_image);
	Ref<Image> get_splat_map_2() const { return splat_map_2; }
	void set_hole_map(const Ref<Image> &p_image);
	Ref<Image> get_hole_map() const { return hole_map; }
	void set_layers(const TypedArray<FellowTerrainLayer> &p_layers);
	TypedArray<FellowTerrainLayer> get_layers() const { return layers; }
	void set_vertex_spacing(float p_spacing);
	float get_vertex_spacing() const { return vertex_spacing; }
	void set_patch_size(int p_size);
	int get_patch_size() const { return patch_size; }
	void set_lod_distance(float p_distance);
	float get_lod_distance() const { return lod_distance; }
	void set_morph_ratio(float p_ratio);
	float get_morph_ratio() const { return morph_ratio; }
	void set_height_blend(float p_blend);
	float get_height_blend() const { return height_blend; }
	void set_macro_variation(float p_variation);
	float get_macro_variation() const { return macro_variation; }
	void set_debug_view(DebugView p_view);
	DebugView get_debug_view() const { return debug_view; }
	void set_virtual_texture(bool p_enable);
	bool is_virtual_texture() const { return virtual_texture; }
	void set_virtual_texture_texels_per_meter(float p_texels);
	float get_virtual_texture_texels_per_meter() const { return virtual_texture_texels_per_meter; }
	void set_virtual_texture_lod_bias(float p_bias);
	float get_virtual_texture_lod_bias() const { return virtual_texture_lod_bias; }
	bool is_virtual_texture_active() const { return _vt_active(); }
	Dictionary get_virtual_texture_stats() const;
	void set_cast_shadows(bool p_enable);
	bool is_casting_shadows() const { return cast_shadows; }
	void set_render_layer_mask(uint32_t p_mask);
	uint32_t get_render_layer_mask() const { return render_layer_mask; }
	void set_collision_enabled(bool p_enable);
	bool is_collision_enabled() const { return collision_enabled; }
	void set_collision_layer(uint32_t p_layer);
	uint32_t get_collision_layer() const { return collision_layer; }
	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const { return collision_mask; }
	void set_collision_region_size(int p_size);
	int get_collision_region_size() const { return collision_region_size; }
	void set_region_group(const StringName &p_group);
	StringName get_region_group() const { return region_group; }
	Array get_region_neighbors() const;
	Array split_into_regions(int p_region_quads, const String &p_directory, Node *p_streamer = nullptr);
	void set_foliage(const TypedArray<FellowTerrainFoliage> &p_foliage);
	TypedArray<FellowTerrainFoliage> get_foliage() const { return foliage; }
	// Decision 0258: the terrain (its patches and foliage) keeps this share of its pixels, dithered (the other share with
	// p_other_share). A streamer crossing a region over with its proxy calls it.
	void fellow_set_dither_alpha(float p_alpha, bool p_other_share);
	void set_foliage_cells_per_frame(int p_cells);
	int get_foliage_cells_per_frame() const { return foliage_cells_per_frame; }

	void update_heightmap();
	// Builds the terrain's data now, out of the tree (any thread: a streaming cell's worker thread, decision 0173), so
	// that entering the world makes only its collision and instances.
	void prepare_data();
	// Decision 0174: a coarse grid of the terrain (about p_quads quads a side, its own local space) for a streaming
	// cell's proxy: positions, normals, linear vertex colours (the layers' colours and textures' means by their weights)
	// and indices, without the triangles at holes.
	Array make_proxy_arrays(int p_quads);
	void sculpt(const Vector3 &p_global, float p_radius, float p_strength, SculptMode p_mode, float p_target_height = 0.0f);
	void paint(const Vector3 &p_global, float p_radius, int p_layer, float p_strength);
	void _sculpt_local(const Vector3 &p_global, float p_radius, float p_strength, SculptMode p_mode, float p_target_height);
	void _paint_local(const Vector3 &p_global, float p_radius, int p_layer, float p_strength);
	void _paint_holes_local(const Vector3 &p_global, float p_radius, bool p_hole);
	void blit_heightmap_region(const Ref<Image> &p_region, const Vector2i &p_position);
	void blit_splat_region(int p_map, const Ref<Image> &p_region, const Vector2i &p_position);
	void paint_holes(const Vector3 &p_global, float p_radius, bool p_hole);
	void blit_hole_region(const Ref<Image> &p_region, const Vector2i &p_position);
	bool is_hole(const Vector3 &p_global) const;
	int bake_foliage_impostors(const String &p_directory, int p_frames = 8, int p_resolution = 128);
	bool is_baking_impostors() const { return impostor_bakes_pending > 0; }
	float get_height(const Vector3 &p_global) const;
	Vector3 get_normal(const Vector3 &p_global) const;
	PackedFloat32Array get_layer_weights(const Vector3 &p_global) const;
	AABB get_aabb() const;
	Ref<ShaderMaterial> get_material() const { return material; }
	Dictionary get_stats() const;

	static Ref<Image> heightmap_from_image(const Ref<Image> &p_image, float p_min_height, float p_max_height);

	PackedStringArray get_configuration_warnings() const override;

	FellowTerrain3D();
	~FellowTerrain3D();
};

VARIANT_ENUM_CAST(FellowTerrain3D::DebugView);
VARIANT_ENUM_CAST(FellowTerrain3D::SculptMode);

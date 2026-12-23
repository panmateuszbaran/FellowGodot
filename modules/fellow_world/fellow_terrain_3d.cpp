/**************************************************************************/
/*  fellow_terrain_3d.cpp                                                 */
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

#include "fellow_terrain_3d.h"

#include "fellow_cell_proxies.h"
#include "fellow_impostor_baker.h"

#include "core/config/engine.h"
#include "core/io/dir_access.h"
#include "core/io/resource_saver.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/object/worker_thread_pool.h"
#include "core/os/os.h"
#include "scene/3d/camera_3d.h"
#include "scene/main/viewport.h"
#include "scene/resources/3d/world_3d.h"
#include "scene/resources/material.h"
#include "scene/resources/mesh.h"
#include "scene/resources/packed_scene.h"
#include "servers/physics_3d/physics_server_3d.h"
#include "servers/rendering/fellow_settings.h"
#include "servers/rendering/renderer_rd/effects/fellow_strands.h"
#include "servers/rendering/rendering_server.h"

#include "modules/fellow_fluid/fellow_node_warnings.h"
#include "modules/fellow_fluid/fellow_shared_shaders.h"

#include <type_traits>

#ifdef TOOLS_ENABLED
#include "editor/scene/3d/node_3d_editor_plugin.h"
#endif

// ---------------------------------------------------------------------------------------------------------------------
// FellowTerrainLayer

void FellowTerrainLayer::set_albedo_texture(const Ref<Texture2D> &p_texture) {
	albedo_texture = p_texture;
	emit_changed();
}

void FellowTerrainLayer::set_albedo_color(const Color &p_color) {
	albedo_color = p_color;
	emit_changed();
}

void FellowTerrainLayer::set_height_in_albedo_alpha(bool p_enable) {
	height_in_albedo_alpha = p_enable;
	emit_changed();
}

void FellowTerrainLayer::set_normal_texture(const Ref<Texture2D> &p_texture) {
	normal_texture = p_texture;
	emit_changed();
}

void FellowTerrainLayer::set_normal_strength(float p_strength) {
	normal_strength = CLAMP(p_strength, 0.0f, 4.0f);
	emit_changed();
}

void FellowTerrainLayer::set_roughness(float p_roughness) {
	roughness = CLAMP(p_roughness, 0.0f, 1.0f);
	emit_changed();
}

void FellowTerrainLayer::set_texture_size(float p_metres) {
	texture_size = MAX(0.01f, p_metres);
	emit_changed();
}

void FellowTerrainLayer::set_triplanar(bool p_enable) {
	triplanar = p_enable;
	emit_changed();
}

void FellowTerrainLayer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_albedo_texture", "texture"), &FellowTerrainLayer::set_albedo_texture);
	ClassDB::bind_method(D_METHOD("get_albedo_texture"), &FellowTerrainLayer::get_albedo_texture);
	ClassDB::bind_method(D_METHOD("set_albedo_color", "color"), &FellowTerrainLayer::set_albedo_color);
	ClassDB::bind_method(D_METHOD("get_albedo_color"), &FellowTerrainLayer::get_albedo_color);
	ClassDB::bind_method(D_METHOD("set_height_in_albedo_alpha", "enable"), &FellowTerrainLayer::set_height_in_albedo_alpha);
	ClassDB::bind_method(D_METHOD("is_height_in_albedo_alpha"), &FellowTerrainLayer::is_height_in_albedo_alpha);
	ClassDB::bind_method(D_METHOD("set_normal_texture", "texture"), &FellowTerrainLayer::set_normal_texture);
	ClassDB::bind_method(D_METHOD("get_normal_texture"), &FellowTerrainLayer::get_normal_texture);
	ClassDB::bind_method(D_METHOD("set_normal_strength", "strength"), &FellowTerrainLayer::set_normal_strength);
	ClassDB::bind_method(D_METHOD("get_normal_strength"), &FellowTerrainLayer::get_normal_strength);
	ClassDB::bind_method(D_METHOD("set_roughness", "roughness"), &FellowTerrainLayer::set_roughness);
	ClassDB::bind_method(D_METHOD("get_roughness"), &FellowTerrainLayer::get_roughness);
	ClassDB::bind_method(D_METHOD("set_texture_size", "metres"), &FellowTerrainLayer::set_texture_size);
	ClassDB::bind_method(D_METHOD("get_texture_size"), &FellowTerrainLayer::get_texture_size);
	ClassDB::bind_method(D_METHOD("set_surface", "surface"), &FellowTerrainLayer::set_surface);
	ClassDB::bind_method(D_METHOD("get_surface"), &FellowTerrainLayer::get_surface);
	ClassDB::bind_method(D_METHOD("set_triplanar", "enable"), &FellowTerrainLayer::set_triplanar);
	ClassDB::bind_method(D_METHOD("is_triplanar"), &FellowTerrainLayer::is_triplanar);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "albedo_texture", PROPERTY_HINT_RESOURCE_TYPE, "Texture2D"), "set_albedo_texture", "get_albedo_texture");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "albedo_color", PROPERTY_HINT_COLOR_NO_ALPHA), "set_albedo_color", "get_albedo_color");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "height_in_albedo_alpha"), "set_height_in_albedo_alpha", "is_height_in_albedo_alpha");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "normal_texture", PROPERTY_HINT_RESOURCE_TYPE, "Texture2D"), "set_normal_texture", "get_normal_texture");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "normal_strength", PROPERTY_HINT_RANGE, "0,4,0.01"), "set_normal_strength", "get_normal_strength");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "roughness", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_roughness", "get_roughness");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "texture_size", PROPERTY_HINT_RANGE, "0.01,100,0.01,or_greater,suffix:m"), "set_texture_size", "get_texture_size");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "surface", PROPERTY_HINT_ENUM, "Stone,Wood,Metal,Tile,Carpet,Gravel,Sand,Snow,Grass,Leaves,Dirt,Mud,Water"), "set_surface", "get_surface");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "triplanar"), "set_triplanar", "is_triplanar");
}

// ---------------------------------------------------------------------------------------------------------------------
// FellowTerrainFoliage

#define FOLIAGE_SETTER(m_setter, m_type, m_member, m_value) \
	void FellowTerrainFoliage::m_setter(m_type p_value) { \
		m_member = m_value; \
		emit_changed(); \
	}

FOLIAGE_SETTER(set_mesh, const Ref<Mesh> &, mesh, p_value)
FOLIAGE_SETTER(set_layer, int, layer, CLAMP(p_value, 0, FellowTerrain3D::MAX_LAYERS - 1))
FOLIAGE_SETTER(set_density, float, density, CLAMP(p_value, 0.0f, 100.0f))
FOLIAGE_SETTER(set_min_weight, float, min_weight, CLAMP(p_value, 0.0f, 1.0f))
FOLIAGE_SETTER(set_range, float, range, MAX(1.0f, p_value))
FOLIAGE_SETTER(set_cell_size, float, cell_size, MAX(0.0f, p_value))
FOLIAGE_SETTER(set_slope_min, float, slope_min, CLAMP(p_value, 0.0f, 90.0f))
FOLIAGE_SETTER(set_slope_max, float, slope_max, CLAMP(p_value, 0.0f, 90.0f))
FOLIAGE_SETTER(set_height_min, float, height_min, p_value)
FOLIAGE_SETTER(set_height_max, float, height_max, p_value)
FOLIAGE_SETTER(set_scale_min, float, scale_min, MAX(0.001f, p_value))
FOLIAGE_SETTER(set_scale_max, float, scale_max, MAX(0.001f, p_value))
FOLIAGE_SETTER(set_random_yaw, bool, random_yaw, p_value)
FOLIAGE_SETTER(set_align_to_normal, float, align_to_normal, CLAMP(p_value, 0.0f, 1.0f))
FOLIAGE_SETTER(set_sink, float, sink, p_value)
FOLIAGE_SETTER(set_cast_shadows, bool, cast_shadows, p_value)
FOLIAGE_SETTER(set_seed, int, seed, p_value)
FOLIAGE_SETTER(set_fade_distance, float, fade_distance, MAX(0.0f, p_value))
FOLIAGE_SETTER(set_impostor, const Ref<Mesh> &, impostor, p_value)
FOLIAGE_SETTER(set_impostor_distance, float, impostor_distance, MAX(0.0f, p_value))
FOLIAGE_SETTER(set_impostor_fade, float, impostor_fade, MAX(0.0f, p_value))
FOLIAGE_SETTER(set_strand_range, float, strand_range, MAX(0.0f, p_value))
FOLIAGE_SETTER(set_strand_blades, int, strand_blades, CLAMP(p_value, 1, 256))
FOLIAGE_SETTER(set_strand_height, float, strand_height, MAX(0.001f, p_value))
FOLIAGE_SETTER(set_strand_spread, float, strand_spread, MAX(0.0f, p_value))
FOLIAGE_SETTER(set_strand_width, float, strand_width, MAX(0.001f, p_value))
FOLIAGE_SETTER(set_strand_lean, float, strand_lean, CLAMP(p_value, 0.0f, 2.0f))
FOLIAGE_SETTER(set_strand_bend, float, strand_bend, CLAMP(p_value, 0.0f, 4.0f))
FOLIAGE_SETTER(set_strand_root_color, const Color &, strand_root_color, p_value)
FOLIAGE_SETTER(set_strand_tip_color, const Color &, strand_tip_color, p_value)

#undef FOLIAGE_SETTER

void FellowTerrainFoliage::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_mesh", "mesh"), &FellowTerrainFoliage::set_mesh);
	ClassDB::bind_method(D_METHOD("get_mesh"), &FellowTerrainFoliage::get_mesh);
	ClassDB::bind_method(D_METHOD("set_layer", "layer"), &FellowTerrainFoliage::set_layer);
	ClassDB::bind_method(D_METHOD("get_layer"), &FellowTerrainFoliage::get_layer);
	ClassDB::bind_method(D_METHOD("set_density", "density"), &FellowTerrainFoliage::set_density);
	ClassDB::bind_method(D_METHOD("get_density"), &FellowTerrainFoliage::get_density);
	ClassDB::bind_method(D_METHOD("set_min_weight", "weight"), &FellowTerrainFoliage::set_min_weight);
	ClassDB::bind_method(D_METHOD("get_min_weight"), &FellowTerrainFoliage::get_min_weight);
	ClassDB::bind_method(D_METHOD("set_range", "metres"), &FellowTerrainFoliage::set_range);
	ClassDB::bind_method(D_METHOD("get_range"), &FellowTerrainFoliage::get_range);
	ClassDB::bind_method(D_METHOD("set_cell_size", "metres"), &FellowTerrainFoliage::set_cell_size);
	ClassDB::bind_method(D_METHOD("get_cell_size"), &FellowTerrainFoliage::get_cell_size);
	ClassDB::bind_method(D_METHOD("set_slope_min", "degrees"), &FellowTerrainFoliage::set_slope_min);
	ClassDB::bind_method(D_METHOD("get_slope_min"), &FellowTerrainFoliage::get_slope_min);
	ClassDB::bind_method(D_METHOD("set_slope_max", "degrees"), &FellowTerrainFoliage::set_slope_max);
	ClassDB::bind_method(D_METHOD("get_slope_max"), &FellowTerrainFoliage::get_slope_max);
	ClassDB::bind_method(D_METHOD("set_height_min", "metres"), &FellowTerrainFoliage::set_height_min);
	ClassDB::bind_method(D_METHOD("get_height_min"), &FellowTerrainFoliage::get_height_min);
	ClassDB::bind_method(D_METHOD("set_height_max", "metres"), &FellowTerrainFoliage::set_height_max);
	ClassDB::bind_method(D_METHOD("get_height_max"), &FellowTerrainFoliage::get_height_max);
	ClassDB::bind_method(D_METHOD("set_scale_min", "scale"), &FellowTerrainFoliage::set_scale_min);
	ClassDB::bind_method(D_METHOD("get_scale_min"), &FellowTerrainFoliage::get_scale_min);
	ClassDB::bind_method(D_METHOD("set_scale_max", "scale"), &FellowTerrainFoliage::set_scale_max);
	ClassDB::bind_method(D_METHOD("get_scale_max"), &FellowTerrainFoliage::get_scale_max);
	ClassDB::bind_method(D_METHOD("set_random_yaw", "enable"), &FellowTerrainFoliage::set_random_yaw);
	ClassDB::bind_method(D_METHOD("is_random_yaw"), &FellowTerrainFoliage::is_random_yaw);
	ClassDB::bind_method(D_METHOD("set_align_to_normal", "amount"), &FellowTerrainFoliage::set_align_to_normal);
	ClassDB::bind_method(D_METHOD("get_align_to_normal"), &FellowTerrainFoliage::get_align_to_normal);
	ClassDB::bind_method(D_METHOD("set_sink", "metres"), &FellowTerrainFoliage::set_sink);
	ClassDB::bind_method(D_METHOD("get_sink"), &FellowTerrainFoliage::get_sink);
	ClassDB::bind_method(D_METHOD("set_cast_shadows", "enable"), &FellowTerrainFoliage::set_cast_shadows);
	ClassDB::bind_method(D_METHOD("is_casting_shadows"), &FellowTerrainFoliage::is_casting_shadows);
	ClassDB::bind_method(D_METHOD("set_seed", "seed"), &FellowTerrainFoliage::set_seed);
	ClassDB::bind_method(D_METHOD("get_seed"), &FellowTerrainFoliage::get_seed);
	ClassDB::bind_method(D_METHOD("set_fade_distance", "metres"), &FellowTerrainFoliage::set_fade_distance);
	ClassDB::bind_method(D_METHOD("get_fade_distance"), &FellowTerrainFoliage::get_fade_distance);
	ClassDB::bind_method(D_METHOD("set_impostor", "mesh"), &FellowTerrainFoliage::set_impostor);
	ClassDB::bind_method(D_METHOD("get_impostor"), &FellowTerrainFoliage::get_impostor);
	ClassDB::bind_method(D_METHOD("set_impostor_distance", "metres"), &FellowTerrainFoliage::set_impostor_distance);
	ClassDB::bind_method(D_METHOD("get_impostor_distance"), &FellowTerrainFoliage::get_impostor_distance);
	ClassDB::bind_method(D_METHOD("set_impostor_fade", "metres"), &FellowTerrainFoliage::set_impostor_fade);
	ClassDB::bind_method(D_METHOD("get_impostor_fade"), &FellowTerrainFoliage::get_impostor_fade);
	ClassDB::bind_method(D_METHOD("set_strand_range", "metres"), &FellowTerrainFoliage::set_strand_range);
	ClassDB::bind_method(D_METHOD("get_strand_range"), &FellowTerrainFoliage::get_strand_range);
	ClassDB::bind_method(D_METHOD("set_strand_blades", "blades"), &FellowTerrainFoliage::set_strand_blades);
	ClassDB::bind_method(D_METHOD("get_strand_blades"), &FellowTerrainFoliage::get_strand_blades);
	ClassDB::bind_method(D_METHOD("set_strand_height", "metres"), &FellowTerrainFoliage::set_strand_height);
	ClassDB::bind_method(D_METHOD("get_strand_height"), &FellowTerrainFoliage::get_strand_height);
	ClassDB::bind_method(D_METHOD("set_strand_spread", "metres"), &FellowTerrainFoliage::set_strand_spread);
	ClassDB::bind_method(D_METHOD("get_strand_spread"), &FellowTerrainFoliage::get_strand_spread);
	ClassDB::bind_method(D_METHOD("set_strand_width", "mm"), &FellowTerrainFoliage::set_strand_width);
	ClassDB::bind_method(D_METHOD("get_strand_width"), &FellowTerrainFoliage::get_strand_width);
	ClassDB::bind_method(D_METHOD("set_strand_lean", "lean"), &FellowTerrainFoliage::set_strand_lean);
	ClassDB::bind_method(D_METHOD("get_strand_lean"), &FellowTerrainFoliage::get_strand_lean);
	ClassDB::bind_method(D_METHOD("set_strand_bend", "bend"), &FellowTerrainFoliage::set_strand_bend);
	ClassDB::bind_method(D_METHOD("get_strand_bend"), &FellowTerrainFoliage::get_strand_bend);
	ClassDB::bind_method(D_METHOD("set_strand_root_color", "color"), &FellowTerrainFoliage::set_strand_root_color);
	ClassDB::bind_method(D_METHOD("get_strand_root_color"), &FellowTerrainFoliage::get_strand_root_color);
	ClassDB::bind_method(D_METHOD("set_strand_tip_color", "color"), &FellowTerrainFoliage::set_strand_tip_color);
	ClassDB::bind_method(D_METHOD("get_strand_tip_color"), &FellowTerrainFoliage::get_strand_tip_color);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "mesh", PROPERTY_HINT_RESOURCE_TYPE, "Mesh"), "set_mesh", "get_mesh");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "layer", PROPERTY_HINT_RANGE, "0,8,1"), "set_layer", "get_layer");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "density", PROPERTY_HINT_RANGE, "0,100,0.001,or_greater,suffix:/m\u00b2"), "set_density", "get_density");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_weight", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_min_weight", "get_min_weight");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "range", PROPERTY_HINT_RANGE, "1,2000,0.1,or_greater,suffix:m"), "set_range", "get_range");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cell_size", PROPERTY_HINT_RANGE, "0,512,0.1,or_greater,suffix:m"), "set_cell_size", "get_cell_size");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "slope_min", PROPERTY_HINT_RANGE, "0,90,0.1,degrees"), "set_slope_min", "get_slope_min");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "slope_max", PROPERTY_HINT_RANGE, "0,90,0.1,degrees"), "set_slope_max", "get_slope_max");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "height_min", PROPERTY_HINT_NONE, "suffix:m"), "set_height_min", "get_height_min");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "height_max", PROPERTY_HINT_NONE, "suffix:m"), "set_height_max", "get_height_max");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "scale_min", PROPERTY_HINT_RANGE, "0.001,10,0.001,or_greater"), "set_scale_min", "get_scale_min");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "scale_max", PROPERTY_HINT_RANGE, "0.001,10,0.001,or_greater"), "set_scale_max", "get_scale_max");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "random_yaw"), "set_random_yaw", "is_random_yaw");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "align_to_normal", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_align_to_normal", "get_align_to_normal");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "sink", PROPERTY_HINT_RANGE, "-10,10,0.001,or_greater,or_less,suffix:m"), "set_sink", "get_sink");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "cast_shadows"), "set_cast_shadows", "is_casting_shadows");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "seed"), "set_seed", "get_seed");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fade_distance", PROPERTY_HINT_RANGE, "0,500,0.1,or_greater,suffix:m"), "set_fade_distance", "get_fade_distance");
	ADD_GROUP("Impostor", "impostor");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "impostor", PROPERTY_HINT_RESOURCE_TYPE, "Mesh"), "set_impostor", "get_impostor");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "impostor_distance", PROPERTY_HINT_RANGE, "0,2000,0.1,or_greater,suffix:m"), "set_impostor_distance", "get_impostor_distance");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "impostor_fade", PROPERTY_HINT_RANGE, "0,200,0.1,or_greater,suffix:m"), "set_impostor_fade", "get_impostor_fade");
	ADD_GROUP("Strands", "strand_");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "strand_range", PROPERTY_HINT_RANGE, "0,200,0.1,or_greater,suffix:m"), "set_strand_range", "get_strand_range");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "strand_blades", PROPERTY_HINT_RANGE, "1,256,1"), "set_strand_blades", "get_strand_blades");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "strand_height", PROPERTY_HINT_RANGE, "0.001,5,0.001,or_greater,suffix:m"), "set_strand_height", "get_strand_height");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "strand_spread", PROPERTY_HINT_RANGE, "0,2,0.001,or_greater,suffix:m"), "set_strand_spread", "get_strand_spread");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "strand_width", PROPERTY_HINT_RANGE, "0.001,50,0.01,or_greater,suffix:mm"), "set_strand_width", "get_strand_width");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "strand_lean", PROPERTY_HINT_RANGE, "0,2,0.01"), "set_strand_lean", "get_strand_lean");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "strand_bend", PROPERTY_HINT_RANGE, "0,4,0.01"), "set_strand_bend", "get_strand_bend");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "strand_root_color", PROPERTY_HINT_COLOR_NO_ALPHA), "set_strand_root_color", "get_strand_root_color");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "strand_tip_color", PROPERTY_HINT_COLOR_NO_ALPHA), "set_strand_tip_color", "get_strand_tip_color");
}

// ---------------------------------------------------------------------------------------------------------------------
// The shader. One code for every terrain (FellowSharedShaders: compiled once a session). The vertex stage places a
// patch's grid (VERTEX.xz: grid units, 0..patch_size) at INSTANCE_CUSTOM.xy (terrain-local metres) with its level's
// cell (INSTANCE_CUSTOM.z: the level), morphs its odd vertices onto the next coarser grid between the level's morph
// distances from `lod_camera` (CDLOD), and reads the height at the level plus the morph (a coarser mip as it morphs: the
// distant ground smoothed like its grid, and the same height on both sides of a level's edge).

// Milestone 392 (decision 0549): p_sampled, the layers' textures declared and read — bit i a layer's albedo, bit 16 + i
// its normal map. Every one but on the Compatibility renderer, where a web browser's or a phone's 16 texture units do not
// hold nine layers' two (FellowTerrain3D::_sampled_layer_textures()); a layer without its texture reads the same
// constant either way.
static constexpr uint32_t TERRAIN_SAMPLED_ALL = 0x01ff01ffu;

static String _terrain_shader_code(bool p_holes = false, bool p_vt = false, uint32_t p_sampled = TERRAIN_SAMPLED_ALL) {
	String code = R"(shader_type spatial;
render_mode cull_back;

uniform sampler2D heightmap : filter_linear_mipmap, repeat_disable;
uniform sampler2D normalmap : filter_linear_mipmap_anisotropic, repeat_disable;
uniform sampler2D splat_0 : filter_linear_mipmap, repeat_disable;
uniform sampler2D splat_1 : filter_linear_mipmap, repeat_disable;
uniform vec2 map_texels = vec2(1.0);
uniform vec2 map_extent = vec2(0.0);
uniform float spacing = 1.0;
uniform vec4 morph[16];
uniform mat3 terrain_basis = mat3(1.0);
uniform float height_blend = 0.3;
uniform float macro_variation = 0.15;
uniform int debug_view = 0;
uniform float edge_exact = 0.0;
uniform vec2 world_offset = vec2(0.0);
uniform vec4 layer_color[9];
uniform vec4 layer_params[9];
uniform vec4 layer_flags[9];
instance uniform vec3 lod_camera;
)";
	if (p_holes) {
		// Decision 0172: a texel above half is a hole at that vertex.
		code += "uniform sampler2D holemap : filter_nearest, repeat_disable;\n";
	}
	if (p_vt) {
		// Milestone 70 (decision 0178): the material from its virtual texture's pages (FellowTerrainVT): the page table
		// (a level per mip: the slot of the page or of its nearest baked ancestor), the atlas, without mips (a page's
		// border holds the bilinear and up to 4:1 anisotropic taps), and the overview (the coarsest mip, with its mips).
		code += R"(uniform sampler2D vt_table : filter_nearest, repeat_disable;
uniform sampler2D vt_albedo : filter_linear_mipmap_anisotropic, repeat_disable;
uniform sampler2D vt_normal : filter_linear_mipmap_anisotropic, repeat_disable;
uniform sampler2D vt_overview_albedo : filter_linear_mipmap_anisotropic, repeat_disable;
uniform sampler2D vt_overview_normal : filter_linear_mipmap_anisotropic, repeat_disable;
uniform vec4 vt_params; // texels per metre, the table's mips, 1 / the atlas's texels, the lod bias
)";
	} else {
		for (int i = 0; i < FellowTerrain3D::MAX_LAYERS; i++) {
			if (p_sampled & (1u << i)) {
				code += vformat("uniform sampler2D albedo_%d : source_color, hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;\n", i);
			}
			if (p_sampled & (1u << (16 + i))) {
				code += vformat("uniform sampler2D normal_%d : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;\n", i);
			}
		}
	}
	code += R"(
varying vec3 v_local;
varying float v_lod;

vec2 map_uv(vec2 p) {
	return (p / spacing + 0.5) / map_texels;
}

void vertex() {
	float level = INSTANCE_CUSTOM.z;
	float cell = spacing * exp2(level);
	vec2 base = INSTANCE_CUSTOM.xy;
	vec2 g = VERTEX.xz;
	vec2 p = base + g * cell;
	float h0 = textureLod(heightmap, map_uv(p), level).r;
	vec4 m = morph[int(level)];
	float k = clamp((distance(vec3(p.x, h0, p.y), lod_camera) - m.x) * m.y, 0.0, 1.0);
	g -= fract(g * 0.5) * 2.0 * k;
	g = min(g, (map_extent - base) / cell);
	p = base + g * cell;
	vec2 uv = map_uv(p);
	float lod = level + k;
	// A region's border (decision 0173): the exact heights and normals, as its neighbour draws the same vertices (a
	// mip sees one side of the edge only).
	if (edge_exact > 0.5 && (p.x < 0.25 * spacing || p.y < 0.25 * spacing || p.x > map_extent.x - 0.25 * spacing || p.y > map_extent.y - 0.25 * spacing)) {
		lod = 0.0;
	}
	float h = textureLod(heightmap, uv, lod).r;
	VERTEX = vec3(g.x, h, g.y);
	vec2 n2 = textureLod(normalmap, uv, lod).rg * 2.0 - 1.0;
	vec3 n = vec3(n2.x, sqrt(max(0.0, 1.0 - dot(n2, n2))), n2.y);
	// The instance's basis scales x and z by the cell (the MultiMesh's normals are multiplied by it): divided here.
	NORMAL = vec3(n.x / cell, n.y, n.z / cell);
	v_local = vec3(p.x, h, p.y);
	v_lod = lod;
}

float hash12(vec2 p) {
	vec3 p3 = fract(vec3(p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

float value_noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash12(i), hash12(i + vec2(1.0, 0.0)), u.x), mix(hash12(i + vec2(0.0, 1.0)), hash12(i + vec2(1.0, 1.0)), u.x), u.y);
}

vec2 unpack_normal(vec4 t, float strength) {
	return (t.xy * 2.0 - 1.0) * strength;
}

// Milestone 396 (decision 0553): the albedo worked out in linear light on every renderer. The Compatibility renderer
// reads source_color textures undecoded and takes ALBEDO as sRGB (its scene shader converts it to linear after the
// material's code): there the layers' texels are decoded here and the result encoded back (milestone 421: not with its
// linear materials, which do both).
vec4 albedo_texel(vec4 t) {
#if CURRENT_RENDERER == RENDERER_COMPATIBILITY && !defined(FELLOW_COMPATIBILITY_LINEAR_MATERIALS)
	return vec4(mix(t.rgb / 12.92, pow((t.rgb + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), t.rgb)), t.a);
#else
	return t;
#endif
}

vec3 albedo_out(vec3 c) {
#if CURRENT_RENDERER == RENDERER_COMPATIBILITY && !defined(FELLOW_COMPATIBILITY_LINEAR_MATERIALS)
	c = max(c, vec3(0.0));
	return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
#else
	return c;
#endif
}
)";
	if (p_vt) {
		code += R"(
// The overview (the coarsest mip, one page over the whole map, with its own mips): read with the fragment's gradients
// (in the mip-0 texels), the hardware choosing its level.
void vt_overview(vec2 gx, vec2 gy, out vec4 r_albedo, out vec4 r_normal) {
	float s = 1.0 / (128.0 * exp2(vt_params.y - 1.0));
	vec2 uv = v_local.xz * vt_params.x * s;
	r_albedo = textureGrad(vt_overview_albedo, uv, gx * s, gy * s);
	r_normal = textureGrad(vt_overview_normal, uv, gx * s, gy * s);
}

// A mip's page under the fragment: the table's entry (the page's slot, or its nearest baked ancestor's), the atlas
// read with the fragment's gradients at the mip drawn; the overview where no page over it is baked. Returns the mip
// drawn.
float vt_page(float level, vec2 gx, vec2 gy, out vec4 r_albedo, out vec4 r_normal) {
	int lv = int(level);
	vec2 vp = v_local.xz * (vt_params.x / 128.0);
	ivec2 size = textureSize(vt_table, lv);
	ivec2 pg = clamp(ivec2(floor(vp * exp2(-level))), ivec2(0), size - 1);
	vec4 e = floor(texelFetch(vt_table, pg, lv) * 255.0 + 0.5);
	if (e.a < 128.0) {
		vt_overview(gx, gy, r_albedo, r_normal);
		return vt_params.y - 1.0;
	}
	float scale = exp2(-e.b);
	vec2 pp = vp * scale;
	vec2 at = e.rg * 136.0 + 4.0 + (pp - floor(pp)) * 128.0;
	vec2 auv = at * vt_params.z;
	// The footprint in the mip's texels, kept within the page's border (up to 6 texels long; longer only where the quad
	// straddles a silhouette, whose taps would reach the next slot).
	vec2 ga = gx * scale;
	vec2 gb = gy * scale;
	ga *= min(1.0, 6.0 / max(length(ga), 1e-8)) * vt_params.z;
	gb *= min(1.0, 6.0 / max(length(gb), 1e-8)) * vt_params.z;
	r_albedo = textureGrad(vt_albedo, auv, ga, gb);
	r_normal = textureGrad(vt_normal, auv, ga, gb);
	return e.b;
}
)";
	}
	// A layer: its albedo (alpha: its height, or 0.5) and its normal in terrain space, from the top (x, -z) or three
	// projections (UDN blend), with explicit gradients (sampled inside branches). A texture the layer has not got is not
	// read (layer_flags: albedo, normal, height in the albedo's alpha), nor a projection that weighs under 1 %.
	for (int i = 0; i < (p_vt ? 0 : FellowTerrain3D::MAX_LAYERS); i++) {
		String f = R"(
void layer_#(vec3 pl, vec3 dpdx, vec3 dpdy, vec3 nw, vec3 blend, out vec4 r_albedo, out vec3 r_normal) {
	float s = layer_params[#].x;
	float strength = layer_params[#].z;
	vec4 f = layer_flags[#];
	if (layer_params[#].w > 0.5) {
		vec3 sgn = sign(nw + vec3(1e-6));
		vec4 a = vec4(0.0);
		vec3 n = vec3(0.0);
		float wsum = 0.0;
		if (blend.x > 0.01) {
			vec2 u = vec2(pl.z * sgn.x, -pl.y) * s;
			vec2 gx = vec2(dpdx.z * sgn.x, -dpdx.y) * s;
			vec2 gy = vec2(dpdy.z * sgn.x, -dpdy.y) * s;
			a += (f.x > 0.5 ? albedo_texel(textureGrad(albedo_#, u, gx, gy)) : vec4(1.0)) * blend.x;
			vec2 t = f.y > 0.5 ? unpack_normal(textureGrad(normal_#, u, gx, gy), strength) : vec2(0.0);
			t.x *= sgn.x;
			n += vec3(nw.x, t.y + nw.y, t.x + nw.z) * blend.x;
			wsum += blend.x;
		}
		if (blend.y > 0.01) {
			vec2 u = vec2(pl.x, -pl.z) * s;
			vec2 gx = vec2(dpdx.x, -dpdx.z) * s;
			vec2 gy = vec2(dpdy.x, -dpdy.z) * s;
			a += (f.x > 0.5 ? albedo_texel(textureGrad(albedo_#, u, gx, gy)) : vec4(1.0)) * blend.y;
			vec2 t = f.y > 0.5 ? unpack_normal(textureGrad(normal_#, u, gx, gy), strength) : vec2(0.0);
			n += vec3(t.x + nw.x, nw.y, t.y + nw.z) * blend.y;
			wsum += blend.y;
		}
		if (blend.z > 0.01) {
			vec2 u = vec2(-pl.x * sgn.z, -pl.y) * s;
			vec2 gx = vec2(-dpdx.x * sgn.z, -dpdx.y) * s;
			vec2 gy = vec2(-dpdy.x * sgn.z, -dpdy.y) * s;
			a += (f.x > 0.5 ? albedo_texel(textureGrad(albedo_#, u, gx, gy)) : vec4(1.0)) * blend.z;
			vec2 t = f.y > 0.5 ? unpack_normal(textureGrad(normal_#, u, gx, gy), strength) : vec2(0.0);
			t.x *= -sgn.z;
			n += vec3(t.x + nw.x, t.y + nw.y, nw.z) * blend.z;
			wsum += blend.z;
		}
		r_albedo = a / max(wsum, 1e-5);
		r_normal = normalize(n + nw * 1e-5);
	} else {
		vec2 u = vec2(pl.x, -pl.z) * s;
		vec2 gx = vec2(dpdx.x, -dpdx.z) * s;
		vec2 gy = vec2(dpdy.x, -dpdy.z) * s;
		r_albedo = f.x > 0.5 ? albedo_texel(textureGrad(albedo_#, u, gx, gy)) : vec4(1.0);
		vec2 t = f.y > 0.5 ? unpack_normal(textureGrad(normal_#, u, gx, gy), strength) : vec2(0.0);
		r_normal = normalize(vec3(t.x + nw.x, nw.y, t.y + nw.z));
	}
	if (f.z < 0.5) {
		r_albedo.a = 0.5;
	}
}
)";
		if (!(p_sampled & (1u << i))) {
			// (milestone 392: no albedo texture — the flag's constant)
			f = f.replace("(f.x > 0.5 ? albedo_texel(textureGrad(albedo_#, u, gx, gy)) : vec4(1.0))", "vec4(1.0)");
			f = f.replace("f.x > 0.5 ? albedo_texel(textureGrad(albedo_#, u, gx, gy)) : vec4(1.0)", "vec4(1.0)");
		}
		if (!(p_sampled & (1u << (16 + i)))) {
			f = f.replace("f.y > 0.5 ? unpack_normal(textureGrad(normal_#, u, gx, gy), strength) : vec2(0.0)", "vec2(0.0)");
		}
		code += f.replace("#", itos(i));
	}
	code += R"(
void fragment() {
)";
	// The discard of a hole's fragments comes at the end (milestone 146): the texture fetches and dFdx() below take their
	// derivatives from the fragment's quad, undefined where one of its invocations has been discarded — on Intel's GPU
	// the holes' rims differed from frame to frame.
	const String hole_end = p_holes ? "\tif (hole) {\n\t\tdiscard;\n\t}\n" : "";
	if (p_holes) {
		// The triangle under the fragment (the mesh's: the diagonal from (x + 1, z) to (x, z + 1), as the collision's) is
		// not drawn when one of its vertices is a hole.
		code += R"(	bool hole;
	{
		vec2 g = v_local.xz / spacing;
		vec2 c = floor(g);
		vec2 f = g - c;
		ivec2 i = ivec2(c);
		ivec2 hi = ivec2(map_texels) - 1;
		float hb = texelFetch(holemap, clamp(i + ivec2(1, 0), ivec2(0), hi), 0).r;
		float hc = texelFetch(holemap, clamp(i + ivec2(0, 1), ivec2(0), hi), 0).r;
		float ho = texelFetch(holemap, clamp(f.x + f.y <= 1.0 ? i : i + ivec2(1, 1), ivec2(0), hi), 0).r;
		hole = max(ho, max(hb, hc)) > 0.5;
	}
)";
	}
	if (p_vt) {
		code += R"(	// The mip whose texels a fragment covers (up to 4:1 along its longer axis: anisotropic taps within the page), and
	// the next coarser one blended in; at the coarsest mip and beyond, the overview alone.
	vec3 dpdx = dFdx(v_local);
	vec3 dpdy = dFdy(v_local);
	vec2 gx = dpdx.xz * vt_params.x;
	vec2 gy = dpdy.xz * vt_params.x;
	float lx = length(gx);
	float ly = length(gy);
	float lod = max(log2(max(max(max(lx, ly) * 0.25, min(lx, ly)), 1e-8)) + vt_params.w, 0.0);
	float top = vt_params.y - 1.0;
	vec4 a0;
	vec4 n0;
	float m0 = top;
	if (lod >= top) {
		vt_overview(gx, gy, a0, n0);
	} else {
		float l0 = floor(lod);
		float tl = lod - l0;
		m0 = vt_page(l0, gx, gy, a0, n0);
		if (tl > 0.02) {
			vec4 a1;
			vec4 n1;
			if (l0 + 1.0 >= top) {
				vt_overview(gx, gy, a1, n1);
			} else {
				vt_page(l0 + 1.0, gx, gy, a1, n1);
			}
			a0 = mix(a0, a1, tl);
			n0 = mix(n0, n1, tl);
		}
	}
	vec3 albedo = mix(a0.rgb / 12.92, pow((a0.rgb + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), a0.rgb));
	float rough = a0.a;
	vec2 nxz = n0.xy * 2.0 - 1.0;
	vec3 n = vec3(nxz.x, sqrt(max(0.0, 1.0 - dot(nxz, nxz))), nxz.y);
	vec3 nf = normalize(terrain_basis * n);
	if (debug_view == 1) {
		vec3 pal[6] = vec3[](vec3(0.9, 0.2, 0.2), vec3(0.95, 0.75, 0.2), vec3(0.3, 0.8, 0.3), vec3(0.2, 0.6, 0.95), vec3(0.6, 0.35, 0.9), vec3(0.85, 0.85, 0.85));
		int l = int(floor(v_lod));
		albedo = mix(pal[l % 6], pal[(l + 1) % 6], fract(v_lod));
	} else if (debug_view == 2) {
		// The page drawn: its mip as a colour (the overview's the coarsest), its edges darker.
		vec3 pal[6] = vec3[](vec3(0.9, 0.2, 0.2), vec3(0.95, 0.75, 0.2), vec3(0.3, 0.8, 0.3), vec3(0.2, 0.6, 0.95), vec3(0.6, 0.35, 0.9), vec3(0.85, 0.85, 0.85));
		vec2 pp = v_local.xz * (vt_params.x / 128.0) * exp2(-m0);
		vec2 e = abs(pp - floor(pp + 0.5));
		albedo = pal[int(m0) % 6] * (min(e.x, e.y) < 0.02 ? 0.4 : 1.0);
	}
	ALBEDO = albedo;
	ROUGHNESS = rough;
	NORMAL = normalize((VIEW_MATRIX * vec4(nf, 0.0)).xyz);
)";
		code += hole_end + "}\n";
		return code;
	}
	code += R"(	vec2 uv = map_uv(v_local.xz);
	vec2 n2 = texture(normalmap, uv).rg * 2.0 - 1.0;
	vec3 nw = normalize(vec3(n2.x, sqrt(max(0.0, 1.0 - dot(n2, n2))), n2.y));
	vec4 s0 = texture(splat_0, uv);
	vec4 s1 = texture(splat_1, uv);
	float w[9];
	w[1] = s0.r;
	w[2] = s0.g;
	w[3] = s0.b;
	w[4] = s0.a;
	w[5] = s1.r;
	w[6] = s1.g;
	w[7] = s1.b;
	w[8] = s1.a;
	w[0] = max(0.0, 1.0 - (s0.r + s0.g + s0.b + s0.a + s1.r + s1.g + s1.b + s1.a));
	vec3 dpdx = dFdx(v_local);
	vec3 dpdy = dFdy(v_local);
	vec3 blend = pow(abs(nw), vec3(4.0));
	blend /= max(dot(blend, vec3(1.0)), 1e-5);
	// The layers' textures and the macro variation in the region group's space (decision 0173: 0 for a lone terrain),
	// continuous from one region to the next.
	vec3 pw = v_local + vec3(world_offset.x, 0.0, world_offset.y);
	float top = -1e9;
)";
	// Each layer's albedo, normal and blend value in its own variables (no array indexed at run time: kept in
	// registers), sampled only where its weight is above 0.002.
	for (int i = 0; i < FellowTerrain3D::MAX_LAYERS; i++) {
		code += vformat(R"(	vec4 alb_%d = vec4(0.0);
	vec3 nrm_%d = nw;
	float v_%d = -1e9;
	if (w[%d] > 0.002) {
		layer_%d(pw, dpdx, dpdy, nw, blend, alb_%d, nrm_%d);
		v_%d = w[%d] + alb_%d.a * height_blend;
		top = max(top, v_%d);
	}
)",
				i, i, i, i, i, i, i, i, i, i, i);
	}
	code += R"(	vec3 albedo = vec3(0.0);
	vec3 n = vec3(0.0);
	float rough = 0.0;
	float total = 0.0;
	float b;
)";
	for (int i = 0; i < FellowTerrain3D::MAX_LAYERS; i++) {
		code += vformat(R"(	b = v_%d > -1e8 ? (height_blend > 0.0 ? max(v_%d - (top - 0.15), 0.0) * w[%d] : w[%d]) : 0.0;
	albedo += alb_%d.rgb * layer_color[%d].rgb * b;
	n += nrm_%d * b;
	rough += layer_params[%d].y * b;
	total += b;
)",
				i, i, i, i, i, i, i, i);
	}
	code += R"(	total = max(total, 1e-5);
	albedo /= total;
	rough /= total;
	float mv = value_noise(pw.xz * 0.013) * 0.6 + value_noise(pw.xz * 0.071) * 0.4;
	albedo *= mix(1.0, 0.7 + 0.6 * mv, macro_variation);
	vec3 nf = normalize(terrain_basis * normalize(n + vec3(0.0, 1e-5, 0.0)));
	if (debug_view == 1) {
		// The level of detail (and the morph to the next) as colours.
		vec3 pal[6] = vec3[](vec3(0.9, 0.2, 0.2), vec3(0.95, 0.75, 0.2), vec3(0.3, 0.8, 0.3), vec3(0.2, 0.6, 0.95), vec3(0.6, 0.35, 0.9), vec3(0.85, 0.85, 0.85));
		int l0 = int(floor(v_lod));
		albedo = mix(pal[l0 % 6], pal[(l0 + 1) % 6], fract(v_lod));
	}
	ALBEDO = albedo_out(albedo);
	ROUGHNESS = rough;
	NORMAL = normalize((VIEW_MATRIX * vec4(nf, 0.0)).xyz);
)";
	code += hole_end + "}\n";
	return code;
}

// ---------------------------------------------------------------------------------------------------------------------
// FellowTerrain3D: data

Ref<Image> FellowTerrain3D::heightmap_from_image(const Ref<Image> &p_image, float p_min_height, float p_max_height) {
	ERR_FAIL_COND_V(p_image.is_null() || p_image->is_empty(), Ref<Image>());
	Ref<Image> img = p_image->duplicate();
	if (img->is_compressed()) {
		img->decompress();
	}
	if (img->has_mipmaps()) {
		img->clear_mipmaps();
	}
	const bool already_metres = img->get_format() == Image::FORMAT_RF || img->get_format() == Image::FORMAT_RH;
	img->convert(Image::FORMAT_RF);
	if (!already_metres) {
		// 0..1 (an 8- or 16-bit grey image) to metres.
		Vector<uint8_t> data = img->get_data();
		float *f = reinterpret_cast<float *>(data.ptrw());
		const int n = img->get_width() * img->get_height();
		for (int i = 0; i < n; i++) {
			f[i] = p_min_height + f[i] * (p_max_height - p_min_height);
		}
		img->set_data(img->get_width(), img->get_height(), false, Image::FORMAT_RF, data);
	}
	return img;
}

void FellowTerrain3D::_build_minmax() {
	minmax.clear();
	minmax_size.clear();
	if (map_w < 2 || map_h < 2) {
		return;
	}
	// Level 0: blocks of patch_size cells (patch_size + 1 texels, the edges shared).
	const int p = patch_size;
	Vector2i size((map_w - 1 + p - 1) / p, (map_h - 1 + p - 1) / p);
	LocalVector<Vector2> level;
	level.resize(size.x * size.y);
	for (int bz = 0; bz < size.y; bz++) {
		for (int bx = 0; bx < size.x; bx++) {
			float lo = 1e30f;
			float hi = -1e30f;
			const int x1 = MIN(map_w - 1, (bx + 1) * p);
			const int z1 = MIN(map_h - 1, (bz + 1) * p);
			for (int z = bz * p; z <= z1; z++) {
				const float *row = heights.ptr() + z * map_w;
				for (int x = bx * p; x <= x1; x++) {
					lo = MIN(lo, row[x]);
					hi = MAX(hi, row[x]);
				}
			}
			level[bz * size.x + bx] = Vector2(lo, hi);
		}
	}
	minmax.push_back(std::move(level));
	minmax_size.push_back(size);
	while (size.x > 1 || size.y > 1) {
		Vector2i up((size.x + 1) / 2, (size.y + 1) / 2);
		LocalVector<Vector2> next;
		next.resize(up.x * up.y);
		const LocalVector<Vector2> &prev = minmax[minmax.size() - 1];
		for (int z = 0; z < up.y; z++) {
			for (int x = 0; x < up.x; x++) {
				Vector2 r(1e30f, -1e30f);
				for (int dz = 0; dz < 2; dz++) {
					for (int dx = 0; dx < 2; dx++) {
						const int sx = x * 2 + dx;
						const int sz = z * 2 + dz;
						if (sx < size.x && sz < size.y) {
							const Vector2 &v = prev[sz * size.x + sx];
							r.x = MIN(r.x, v.x);
							r.y = MAX(r.y, v.y);
						}
					}
				}
				next[z * up.x + x] = r;
			}
		}
		minmax.push_back(std::move(next));
		minmax_size.push_back(up);
		size = up;
	}
}

namespace {
struct NormalsJob {
	const float *h = nullptr;
	uint8_t *out = nullptr;
	int w = 0;
	int d = 0;
	float inv = 1.0f;
};

void _normals_row(void *p_job, uint32_t p_z) {
	const NormalsJob &j = *static_cast<const NormalsJob *>(p_job);
	const int z = int(p_z);
	for (int x = 0; x < j.w; x++) {
		const float hl = j.h[z * j.w + MAX(0, x - 1)];
		const float hr = j.h[z * j.w + MIN(j.w - 1, x + 1)];
		const float hd = j.h[MAX(0, z - 1) * j.w + x];
		const float hu = j.h[MIN(j.d - 1, z + 1) * j.w + x];
		Vector3 n((hl - hr) * j.inv, 1.0f, (hd - hu) * j.inv);
		n.normalize();
		j.out[(z * j.w + x) * 2 + 0] = uint8_t(CLAMP(Math::round((n.x * 0.5f + 0.5f) * 255.0f), 0.0f, 255.0f));
		j.out[(z * j.w + x) * 2 + 1] = uint8_t(CLAMP(Math::round((n.z * 0.5f + 0.5f) * 255.0f), 0.0f, 255.0f));
	}
}
} // namespace

void FellowTerrain3D::_build_normals(Ref<Image> &r_normals) const {
	// RG8: the normal's x and z (y is the rest of the unit length), from central differences of the heights.
	Vector<uint8_t> normal_bytes;
	normal_bytes.resize(map_w * map_h * 2);
	NormalsJob job;
	job.h = heights.ptr();
	job.out = normal_bytes.ptrw();
	job.w = map_w;
	job.d = map_h;
	job.inv = 1.0f / (2.0f * vertex_spacing);
	// On a pool thread (a region instanced by the world streamer, or loaded) the rows are built here: a pool thread
	// waiting for a group blocks on a semaphore, and with every pool thread waiting so the group's rows never run
	// (milestone 69: a hang on a machine of two threads).
	if (map_h >= 256 && WorkerThreadPool::get_singleton()->get_thread_index() < 0) {
		WorkerThreadPool::GroupID group = WorkerThreadPool::get_singleton()->add_native_group_task(&_normals_row, &job, map_h, -1, true, SNAME("FellowTerrain3D normals"));
		WorkerThreadPool::get_singleton()->wait_for_group_task_completion(group, true); // decision 0628
	} else {
		for (int z = 0; z < map_h; z++) {
			_normals_row(&job, z);
		}
	}
	r_normals = Image::create_from_data(map_w, map_h, false, Image::FORMAT_RG8, normal_bytes);
	r_normals->generate_mipmaps();
}

void FellowTerrain3D::_build_mesh() {
	const int p = patch_size;
	PackedVector3Array verts;
	verts.resize((p + 1) * (p + 1));
	Vector3 *vw = verts.ptrw();
	for (int z = 0; z <= p; z++) {
		for (int x = 0; x <= p; x++) {
			vw[z * (p + 1) + x] = Vector3(x, 0, z);
		}
	}
	PackedInt32Array indices;
	indices.resize(p * p * 6);
	int32_t *iw = indices.ptrw();
	int k = 0;
	for (int z = 0; z < p; z++) {
		for (int x = 0; x < p; x++) {
			const int a = z * (p + 1) + x;
			const int b = a + 1;
			const int c = a + (p + 1);
			const int d = c + 1;
			// Clockwise from above (Godot's front faces); every cell's diagonal from b to c, so that a morphed patch is
			// the next coarser grid exactly.
			iw[k++] = a;
			iw[k++] = b;
			iw[k++] = c;
			iw[k++] = b;
			iw[k++] = d;
			iw[k++] = c;
		}
	}
	Array arrays;
	arrays.resize(Mesh::ARRAY_MAX);
	arrays[Mesh::ARRAY_VERTEX] = verts;
	arrays[Mesh::ARRAY_INDEX] = indices;
	patch_mesh.instantiate();
	patch_mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
	// The grid in grid units; heights in metres anywhere on the terrain (the instances scale x and z only).
	patch_mesh->set_custom_aabb(AABB(Vector3(0, height_min - 1.0f, 0), Vector3(p, height_max - height_min + 2.0f, p)));
	if (material.is_valid()) {
		patch_mesh->surface_set_material(0, material);
	}
}

void FellowTerrain3D::_build_splat(int p_map) {
	Ref<Image> s = p_map == 0 ? splat_map : splat_map_2;
	Ref<ImageTexture> &t = p_map == 0 ? splat_texture : splat_texture_2;
	if (s.is_valid() && !s->is_empty()) {
		Ref<Image> c = s->duplicate();
		if (c->is_compressed()) {
			c->decompress();
		}
		c->convert(Image::FORMAT_RGBA8);
		// The foliage's copy (the first mip): read by its tasks.
		splat_cpu_size[p_map] = Vector2i(c->get_width(), c->get_height());
		splat_cpu[p_map].resize(c->get_width() * c->get_height() * 4);
		memcpy(splat_cpu[p_map].ptr(), c->get_data().ptr(), splat_cpu[p_map].size());
		if (!c->has_mipmaps()) {
			c->generate_mipmaps();
		}
		t = ImageTexture::create_from_image(c);
		splat_image[p_map] = c;
	} else {
		Ref<Image> c = Image::create_empty(1, 1, false, Image::FORMAT_RGBA8);
		c->fill(Color(0, 0, 0, 0));
		t = ImageTexture::create_from_image(c);
		splat_cpu[p_map].clear();
		splat_cpu_size[p_map] = Vector2i();
		splat_image[p_map].unref();
	}
}

void FellowTerrain3D::_rebuild_data() {
	static const bool timing = OS::get_singleton()->has_environment("FELLOW_TERRAIN_TIMING");
	uint64_t tt = OS::get_singleton()->get_ticks_usec();
	auto lap = [&](const char *p_what) {
		if (timing) {
			const uint64_t now = OS::get_singleton()->get_ticks_usec();
			print_line(vformat("  rebuild %s: %d us", p_what, int64_t(now - tt)));
			tt = now;
		}
	};
	data_dirty = false;
	edit_heights = Rect2i(); // a rebuild makes everything again
	edit_splat[0] = edit_splat[1] = false;
	edit_splat_rect[0] = edit_splat_rect[1] = Rect2i();
	_clear_foliage(false); // scattered again over the new data
	foliage_dirty = true;
	heights.clear();
	map_w = 0;
	map_h = 0;
	if (heightmap.is_valid() && !heightmap->is_empty()) {
		Ref<Image> img = heightmap;
		if (img->get_format() != Image::FORMAT_RF || img->has_mipmaps()) {
			img = heightmap_from_image(heightmap, 0.0f, 1.0f);
		}
		map_w = img->get_width();
		map_h = img->get_height();
		heights.resize(map_w * map_h);
		const Vector<uint8_t> bytes = img->get_data();
		memcpy(heights.ptr(), bytes.ptr(), sizeof(float) * map_w * map_h);
	}
	height_min = 0.0f;
	height_max = 0.0f;
	if (map_w >= 2 && map_h >= 2) {
		height_min = 1e30f;
		height_max = -1e30f;
		for (uint32_t i = 0; i < heights.size(); i++) {
			height_min = MIN(height_min, heights[i]);
			height_max = MAX(height_max, heights[i]);
		}
	}
	lap("heights");
	_build_minmax();
	lap("minmax");
	top_level = 0;
	while (top_level < MAX_LEVELS - 1 && float(patch_size << (top_level + 1)) < float(MAX(map_w, map_h) - 1)) {
		top_level++;
	}

	if (map_w >= 2 && map_h >= 2) {
		Vector<uint8_t> hdata;
		hdata.resize(sizeof(float) * map_w * map_h);
		memcpy(hdata.ptrw(), heights.ptr(), hdata.size());
		height_image = Image::create_from_data(map_w, map_h, false, Image::FORMAT_RF, hdata);
		height_image->generate_mipmaps();
		lap("height mips");
		height_texture = ImageTexture::create_from_image(height_image);
		lap("height texture");
		_build_normals(normal_image);
		lap("normals");
		normal_texture = ImageTexture::create_from_image(normal_image);
		lap("normal texture");
	} else {
		height_texture.unref();
		normal_texture.unref();
		height_image.unref();
		normal_image.unref();
	}
	for (int i = 0; i < 2; i++) {
		_build_splat(i);
	}
	lap("splats");
	_build_holes();
	_build_mesh();
	lap("holes and mesh");
	if (set.instance[0].is_valid()) {
		// The instances' MultiMeshes onto the new mesh (the old one is freed with its last reference).
		RenderingServer *rs = RenderingServer::get_singleton();
		for (int i = 0; i < 2; i++) {
			rs->multimesh_set_mesh(set.multimesh[i], patch_mesh->get_rid());
			if (set.hole_multimesh[i].is_valid()) {
				rs->multimesh_set_mesh(set.hole_multimesh[i], patch_mesh->get_rid());
			}
		}
		if (holes.is_empty()) {
			_free_hole_instances();
		} else {
			_create_hole_instances();
		}
	}
	material_dirty = true;
	set.selection_valid = false;
	if (is_inside_tree()) {
		_update_collision();
	}
	lap("collision");
	if (region_registered) {
		// New heights: this region's border normals and its neighbours'.
		_refresh_border_normals();
		for (const Variant &n : get_region_neighbors()) {
			Object::cast_to<FellowTerrain3D>(n)->_refresh_border_normals();
		}
	}
	if (is_inside_tree()) {
		_vt_setup(); // new maps: the pages again (not on a worker thread preparing a region: on entering)
	}
	update_configuration_warnings();
}

// Milestone 392 (decision 0549): every layer's two textures on the RenderingDevice renderers (one shader for every
// terrain); on the Compatibility renderer only those the layers have, so that the material's samplers fit a 16-unit
// device (4 maps and one per texture, where nine layers' two would be 22).
uint32_t FellowTerrain3D::_sampled_layer_textures() const {
	if (OS::get_singleton()->get_current_rendering_method() != "gl_compatibility") {
		return TERRAIN_SAMPLED_ALL;
	}
	uint32_t mask = 0;
	for (int i = 0; i < MIN(int(layers.size()), MAX_LAYERS); i++) {
		Ref<FellowTerrainLayer> l = layers[i];
		if (l.is_null()) {
			continue;
		}
		if (l->get_albedo_texture().is_valid()) {
			mask |= 1u << i;
		}
		if (l->get_normal_texture().is_valid()) {
			mask |= 1u << (16 + i);
		}
	}
	return mask;
}

void FellowTerrain3D::_update_material() {
	material_dirty = false;
	const bool vt_on = _vt_active();
	const uint32_t sampled = _sampled_layer_textures();
	if (material.is_null()) {
		material.instantiate();
		if (patch_mesh.is_valid()) {
			patch_mesh->surface_set_material(0, material);
		}
	}
	const Ref<Shader> shader = FellowSharedShaders::shader(_terrain_shader_code(false, vt_on, sampled));
	if (material->get_shader() != shader) {
		material->set_shader(shader);
	}
	if (!holes.is_empty() && hole_material.is_null()) {
		hole_material.instantiate();
	}
	if (hole_material.is_valid()) {
		const Ref<Shader> hole_shader = FellowSharedShaders::shader(_terrain_shader_code(true, vt_on, sampled));
		if (hole_material->get_shader() != hole_shader) {
			hole_material->set_shader(hole_shader);
		}
	}
	if (vt_on) {
		// Milestone 70: the page table and the shared atlas.
		Vector4 vp = vt->get_shader_params();
		vp.w = virtual_texture_lod_bias;
		_set_material_parameter("vt_table", vt->get_page_table());
		_set_material_parameter("vt_albedo", FellowTerrainVT::get_atlas_albedo());
		_set_material_parameter("vt_normal", FellowTerrainVT::get_atlas_normal());
		_set_material_parameter("vt_overview_albedo", vt->get_overview_albedo());
		_set_material_parameter("vt_overview_normal", vt->get_overview_normal());
		_set_material_parameter("vt_params", vp);
	}
	if (hole_material.is_valid()) {
		hole_material->set_shader_parameter("holemap", hole_texture);
	}
	_set_material_parameter("heightmap", height_texture);
	_set_material_parameter("normalmap", normal_texture);
	_set_material_parameter("splat_0", splat_texture);
	_set_material_parameter("splat_1", splat_texture_2);
	_set_material_parameter("map_texels", Vector2(MAX(1, map_w), MAX(1, map_h)));
	_set_material_parameter("map_extent", Vector2(MAX(0, map_w - 1), MAX(0, map_h - 1)) * vertex_spacing);
	_set_material_parameter("spacing", vertex_spacing);
	_set_material_parameter("height_blend", height_blend);
	_set_material_parameter("macro_variation", macro_variation);
	_set_material_parameter("debug_view", int(debug_view));
	_set_material_parameter("edge_exact", region_group.is_empty() ? 0.0f : 1.0f);

	// The levels' ranges (CDLOD): a level's vertices morph onto the next coarser grid from morph_ratio of the way
	// between the finer level's range and its own to its own range, where the coarser level takes over.
	const float node0 = _node_size(0);
	const float r0 = MAX(lod_distance > 0.0f ? lod_distance : 3.0f * node0, 2.5f * node0);
	PackedVector4Array morph;
	morph.resize(MAX_LEVELS);
	for (int l = 0; l < MAX_LEVELS; l++) {
		ranges[l] = r0 * float(1 << l);
		const float prev = l == 0 ? 0.0f : ranges[l - 1];
		const float start = prev + (ranges[l] - prev) * morph_ratio;
		const float end = ranges[l];
		const bool morphs = l < top_level;
		morph.write[l] = Vector4(start, morphs ? 1.0f / MAX(end - start, 1e-3f) : 0.0f, 0, 0);
	}
	_set_material_parameter("morph", morph);

	PackedColorArray colors;
	PackedVector4Array params;
	PackedVector4Array flags;
	_layer_arrays(colors, params, flags);
	for (int i = 0; i < MAX_LAYERS; i++) {
		Ref<FellowTerrainLayer> l = i < layers.size() ? Ref<FellowTerrainLayer>(layers[i]) : Ref<FellowTerrainLayer>();
		_set_material_parameter(vformat("albedo_%d", i), l.is_valid() && !vt_on ? Variant(l->get_albedo_texture()) : Variant());
		_set_material_parameter(vformat("normal_%d", i), l.is_valid() && !vt_on ? Variant(l->get_normal_texture()) : Variant());
	}
	// The linear colours as vectors: a Color reaching a vec4 uniform (or an array of them) is taken as sRGB and converted
	// by the renderer (Forward+, Mobile), so these linear Colors were converted twice (milestones 67-69: layers drew
	// darker than their colour; found by milestone 70's pages, baked from the same values without that conversion).
	PackedVector4Array color_vectors;
	color_vectors.resize(colors.size());
	for (int i = 0; i < colors.size(); i++) {
		const Color &c = colors[i];
		color_vectors.write[i] = Vector4(c.r, c.g, c.b, c.a);
	}
	_set_material_parameter("layer_color", color_vectors);
	_set_material_parameter("layer_params", params);
	_set_material_parameter("layer_flags", flags);
	_update_transforms();
}

void FellowTerrain3D::_layer_arrays(PackedColorArray &r_colors, PackedVector4Array &r_params, PackedVector4Array &r_flags) const {
	r_colors.resize(MAX_LAYERS);
	r_params.resize(MAX_LAYERS);
	r_flags.resize(MAX_LAYERS);
	for (int i = 0; i < MAX_LAYERS; i++) {
		Ref<FellowTerrainLayer> l = i < layers.size() ? Ref<FellowTerrainLayer>(layers[i]) : Ref<FellowTerrainLayer>();
		if (l.is_valid()) {
			// The colour is sRGB (as a material's albedo); the shader and the pages multiply linear texels by it linear.
			r_colors.write[i] = l->get_albedo_color().srgb_to_linear();
			r_params.write[i] = Vector4(1.0f / l->get_texture_size(), l->get_roughness(), l->get_normal_strength(), l->is_triplanar() ? 1.0f : 0.0f);
			r_flags.write[i] = Vector4(l->get_albedo_texture().is_valid() ? 1.0f : 0.0f, l->get_normal_texture().is_valid() ? 1.0f : 0.0f, l->is_height_in_albedo_alpha() ? 1.0f : 0.0f, 0.0f);
		} else {
			r_colors.write[i] = Color(1, 1, 1);
			r_params.write[i] = Vector4(0.25f, 0.9f, 1.0f, 0.0f);
			r_flags.write[i] = Vector4();
		}
	}
}

void FellowTerrain3D::_set_material_parameter(const StringName &p_name, const Variant &p_value) {
	if (material.is_valid()) {
		material->set_shader_parameter(p_name, p_value);
	}
	if (hole_material.is_valid()) {
		hole_material->set_shader_parameter(p_name, p_value);
	}
}

void FellowTerrain3D::_layer_changed() {
	material_dirty = true;
	if (vt) {
		vt->invalidate_all(); // milestone 70: every page again
	}
	if (is_inside_tree()) {
		_update_material();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Rendering

void FellowTerrain3D::_create_instances() {
	if (set.instance[0].is_valid() || !is_inside_tree()) {
		return;
	}
	RenderingServer *rs = RenderingServer::get_singleton();
	const RID scenario = get_world_3d()->get_scenario();
	for (int i = 0; i < 2; i++) {
		set.multimesh[i] = rs->multimesh_create();
		rs->multimesh_set_mesh(set.multimesh[i], patch_mesh.is_valid() ? patch_mesh->get_rid() : RID());
		set.capacity[i] = 0;
		set.instance[i] = rs->instance_create2(set.multimesh[i], scenario);
		rs->instance_attach_object_instance_id(set.instance[i], get_instance_id());
		rs->instance_set_visible(set.instance[i], false);
		// The terrain's shader moves its vertices, but within the mesh's box (the heights' range): the GPU may cull
		// its patches one by one (decision 0034).
		rs->fellow_instance_set_instance_range(set.instance[i], 0.0f, 0.0f, true);
		set.patches[i].clear();
	}
	set.shown = -1;
	set.pending = -1;
	set.selection_valid = false;
	if (!holes.is_empty()) {
		_create_hole_instances();
	}
	_update_instance_settings();
	_update_transforms();
}

// The patches over holes (decision 0172): a second pair of MultiMeshes drawn with the material that discards the
// holes' triangles, so that the rest of the terrain keeps the material without a discard (its early depth test).
void FellowTerrain3D::_create_hole_instances() {
	if (set.hole_instance[0].is_valid() || set.instance[0].is_null() || !is_inside_tree()) {
		return;
	}
	if (hole_material.is_null()) {
		hole_material.instantiate();
		hole_material->set_shader(FellowSharedShaders::shader(_terrain_shader_code(true, _vt_active(), _sampled_layer_textures())));
	}
	material_dirty = true; // the hole material's parameters with the next frame
	RenderingServer *rs = RenderingServer::get_singleton();
	const RID scenario = get_world_3d()->get_scenario();
	for (int i = 0; i < 2; i++) {
		set.hole_multimesh[i] = rs->multimesh_create();
		rs->multimesh_set_mesh(set.hole_multimesh[i], patch_mesh.is_valid() ? patch_mesh->get_rid() : RID());
		set.hole_capacity[i] = 0;
		set.hole_patches[i] = 0;
		set.hole_instance[i] = rs->instance_create2(set.hole_multimesh[i], scenario);
		rs->instance_attach_object_instance_id(set.hole_instance[i], get_instance_id());
		rs->instance_set_visible(set.hole_instance[i], false);
		rs->fellow_instance_set_instance_range(set.hole_instance[i], 0.0f, 0.0f, true);
		rs->instance_geometry_set_material_override(set.hole_instance[i], hole_material->get_rid());
	}
	// The shown patches written again, split.
	if (set.shown >= 0) {
		set.patches[set.shown].clear();
	}
	set.selection_valid = false;
	_update_instance_settings();
	_update_transforms();
}

void FellowTerrain3D::_free_hole_instances() {
	RenderingServer *rs = RenderingServer::get_singleton();
	for (int i = 0; i < 2; i++) {
		if (set.hole_instance[i].is_valid()) {
			rs->free_rid(set.hole_instance[i]);
			set.hole_instance[i] = RID();
		}
		if (set.hole_multimesh[i].is_valid()) {
			rs->free_rid(set.hole_multimesh[i]);
			set.hole_multimesh[i] = RID();
		}
		set.hole_capacity[i] = 0;
		set.hole_patches[i] = 0;
	}
	if (set.shown >= 0) {
		set.patches[set.shown].clear(); // written again, whole
	}
	set.selection_valid = false;
}

void FellowTerrain3D::_free_instances() {
	_free_hole_instances();
	RenderingServer *rs = RenderingServer::get_singleton();
	for (int i = 0; i < 2; i++) {
		if (set.instance[i].is_valid()) {
			rs->free_rid(set.instance[i]);
			set.instance[i] = RID();
		}
		if (set.multimesh[i].is_valid()) {
			rs->free_rid(set.multimesh[i]);
			set.multimesh[i] = RID();
		}
		set.capacity[i] = 0;
		set.patches[i].clear();
	}
	set.shown = -1;
	set.pending = -1;
	set.selection_valid = false;
}

void FellowTerrain3D::_update_instance_settings() {
	RenderingServer *rs = RenderingServer::get_singleton();
	for (int i = 0; i < 2; i++) {
		if (set.instance[i].is_null()) {
			continue;
		}
		rs->instance_geometry_set_cast_shadows_setting(set.instance[i], cast_shadows ? RSE::SHADOW_CASTING_SETTING_ON : RSE::SHADOW_CASTING_SETTING_OFF);
		rs->instance_set_layer_mask(set.instance[i], render_layer_mask);
		rs->instance_set_visible(set.instance[i], i == set.shown && is_visible_in_tree());
		rs->fellow_instance_set_dither_alpha(set.instance[i], dither_alpha, dither_other);
		if (set.hole_instance[i].is_valid()) {
			rs->instance_geometry_set_cast_shadows_setting(set.hole_instance[i], cast_shadows ? RSE::SHADOW_CASTING_SETTING_ON : RSE::SHADOW_CASTING_SETTING_OFF);
			rs->instance_set_layer_mask(set.hole_instance[i], render_layer_mask);
			rs->instance_set_visible(set.hole_instance[i], i == set.shown && is_visible_in_tree());
			rs->fellow_instance_set_dither_alpha(set.hole_instance[i], dither_alpha, dither_other);
		}
	}
	for (KeyValue<uint64_t, FoliageCell *> &kv : foliage_cells) {
		for (const RID &inst : { kv.value->instance, kv.value->impostor_instance }) {
			if (inst.is_valid()) {
				rs->instance_set_layer_mask(inst, render_layer_mask);
				rs->instance_set_visible(inst, is_visible_in_tree());
				rs->fellow_instance_set_dither_alpha(inst, dither_alpha, dither_other);
			}
		}
		// Decision 0422: the blades' shadows and the blades (milestone 429: Compatibility's).
		for (const RID &inst : { kv.value->strand_shadow_instance, kv.value->blade_instance }) {
			if (inst.is_valid()) {
				rs->instance_set_layer_mask(inst, render_layer_mask);
				rs->instance_set_visible(inst, is_visible_in_tree());
			}
		}
		if (kv.value->strands_id != 0) {
			rs->call_on_render_thread(callable_mp_static(&FellowTerrain3D::_rt_strands_visible).bind(kv.value->strands_id, is_visible_in_tree(), render_layer_mask));
		}
	}
}

void FellowTerrain3D::fellow_set_dither_alpha(float p_alpha, bool p_other_share) {
	const float alpha = CLAMP(p_alpha, 0.0f, 1.0f);
	if (alpha == dither_alpha && p_other_share == dither_other) {
		return;
	}
	dither_alpha = alpha;
	dither_other = p_other_share;
	RenderingServer *rs = RenderingServer::get_singleton();
	for (int i = 0; i < 2; i++) {
		for (const RID &inst : { set.instance[i], set.hole_instance[i] }) {
			if (inst.is_valid()) {
				rs->fellow_instance_set_dither_alpha(inst, dither_alpha, dither_other);
			}
		}
	}
	for (KeyValue<uint64_t, FoliageCell *> &kv : foliage_cells) {
		for (const RID &inst : { kv.value->instance, kv.value->impostor_instance }) {
			if (inst.is_valid()) {
				rs->fellow_instance_set_dither_alpha(inst, dither_alpha, dither_other);
			}
		}
	}
}

void FellowTerrain3D::_update_transforms() {
	if (!is_inside_tree()) {
		return;
	}
	const Transform3D xf = get_global_transform();
	RenderingServer *rs = RenderingServer::get_singleton();
	for (int i = 0; i < 2; i++) {
		if (set.instance[i].is_valid()) {
			rs->instance_set_transform(set.instance[i], xf);
		}
		if (set.hole_instance[i].is_valid()) {
			rs->instance_set_transform(set.hole_instance[i], xf);
		}
	}
	set.selection_valid = false;
	_set_material_parameter("terrain_basis", xf.basis.orthonormalized());
	const Vector2 offset = region_group.is_empty() ? Vector2() : Vector2(xf.origin.x, xf.origin.z);
	_set_material_parameter("world_offset", offset);
	if (vt && offset != vt_world_offset) {
		vt_world_offset = offset;
		vt->invalidate_all(); // the layers' textures and the macro variation follow the group's space
	}
	if (body.is_valid()) {
		PhysicsServer3D::get_singleton()->body_set_state(body, PhysicsServer3D::BODY_STATE_TRANSFORM, xf);
	}
	for (KeyValue<uint64_t, FoliageCell *> &kv : foliage_cells) {
		for (const RID &inst : { kv.value->instance, kv.value->impostor_instance }) {
			if (inst.is_valid()) {
				rs->instance_set_transform(inst, xf);
			}
		}
	}
}

Camera3D *FellowTerrain3D::_find_camera() const {
#ifdef TOOLS_ENABLED
	if (Engine::get_singleton()->is_editor_hint()) {
		Node3DEditor *editor = Node3DEditor::get_singleton();
		if (editor && editor->get_last_used_viewport()) {
			return editor->get_last_used_viewport()->get_camera_3d();
		}
		return nullptr;
	}
#endif
	Viewport *vp = get_viewport();
	return vp ? vp->get_camera_3d() : nullptr;
}

AABB FellowTerrain3D::_node_box(int p_level, int p_x, int p_z) const {
	// A node at level L spans blocks of level L + 1 (patch_size << (L + 1) texels).
	const int k = p_level + 1;
	const float size = _node_size(p_level);
	const float x0 = p_x * size;
	const float z0 = p_z * size;
	const float ex = float(map_w - 1) * vertex_spacing;
	const float ez = float(map_h - 1) * vertex_spacing;
	Vector2 mm(height_min, height_max);
	if (k < int(minmax.size())) {
		const Vector2i s = minmax_size[k];
		if (p_x < s.x && p_z < s.y) {
			mm = minmax[k][p_z * s.x + p_x];
		}
	}
	return AABB(Vector3(x0, mm.x, z0), Vector3(MIN(size, ex - x0), mm.y - mm.x, MIN(size, ez - z0)));
}

static inline float _box_distance_squared(const AABB &p_box, const Vector3 &p_point) {
	const Vector3 lo = p_box.position;
	const Vector3 hi = p_box.position + p_box.size;
	const Vector3 c(CLAMP(p_point.x, lo.x, hi.x), CLAMP(p_point.y, lo.y, hi.y), CLAMP(p_point.z, lo.z, hi.z));
	return c.distance_squared_to(p_point);
}

bool FellowTerrain3D::_select_node(int p_level, int p_x, int p_z, const Vector3 &p_camera, LocalVector<Patch> &r_out) const {
	const AABB box = _node_box(p_level, p_x, p_z);
	if (box.size.x <= 0.0f || box.size.z <= 0.0f) {
		return true; // outside the map: nothing to draw, nothing for the parent to draw either
	}
	const float d2 = _box_distance_squared(box, p_camera);
	const float r = ranges[p_level];
	if (d2 > r * r) {
		return false; // beyond this level's range: the parent draws the area
	}
	const float rf = p_level == 0 ? 0.0f : ranges[p_level - 1];
	if (p_level == 0 || d2 > rf * rf) {
		for (int i = 0; i < 4; i++) {
			const int qx = p_x * 2 + (i & 1);
			const int qz = p_z * 2 + (i >> 1);
			if (float(qx) * _node_size(p_level) * 0.5f < float(map_w - 1) * vertex_spacing && float(qz) * _node_size(p_level) * 0.5f < float(map_h - 1) * vertex_spacing) {
				r_out.push_back({ qx, qz, p_level });
			}
		}
		return true;
	}
	for (int i = 0; i < 4; i++) {
		const int cx = p_x * 2 + (i & 1);
		const int cz = p_z * 2 + (i >> 1);
		if (!_select_node(p_level - 1, cx, cz, p_camera, r_out)) {
			r_out.push_back({ cx, cz, p_level }); // the child's area, at this level
		}
	}
	return true;
}

void FellowTerrain3D::_select(const Vector3 &p_camera, LocalVector<Patch> &r_out) const {
	r_out.clear();
	if (map_w < 2 || map_h < 2) {
		return;
	}
	if (!_select_node(top_level, 0, 0, p_camera, r_out)) {
		for (int i = 0; i < 4; i++) {
			const int qx = i & 1;
			const int qz = i >> 1;
			if (float(qx) * _node_size(top_level) * 0.5f < float(map_w - 1) * vertex_spacing && float(qz) * _node_size(top_level) * 0.5f < float(map_h - 1) * vertex_spacing) {
				r_out.push_back({ qx, qz, top_level });
			}
		}
	}
}

void FellowTerrain3D::_write_patches(int p_which, const LocalVector<Patch> &p_patches, const Vector3 &p_camera) {
	RenderingServer *rs = RenderingServer::get_singleton();
	// With holes (decision 0172) the patches over them go to the second MultiMesh; without, everything as before.
	const bool split = set.hole_multimesh[p_which].is_valid();
	LocalVector<Patch> plain;
	LocalVector<Patch> holed;
	if (split) {
		for (const Patch &pt : p_patches) {
			if (_patch_has_holes(pt)) {
				holed.push_back(pt);
			} else {
				plain.push_back(pt);
			}
		}
	}
	auto write = [&](RID p_multimesh, int &r_capacity, const LocalVector<Patch> &p_list, bool p_allocate_empty) {
		const int n = p_list.size();
		if (n > r_capacity || (p_allocate_empty && r_capacity == 0)) {
			r_capacity = MAX(256, int(Math::next_power_of_2(uint32_t(n))));
			rs->multimesh_allocate_data(p_multimesh, r_capacity, RSE::MULTIMESH_TRANSFORM_3D, false, true);
		}
		const int cap = r_capacity;
		Vector<float> values;
		values.resize(cap * 16);
		float *w = values.ptrw();
		for (int i = 0; i < n; i++) {
			const Patch &pt = p_list[i];
			const float cell = vertex_spacing * float(1 << pt.level);
			const float qsize = cell * float(patch_size);
			const float x0 = pt.x * qsize;
			const float z0 = pt.z * qsize;
			float *d = w + i * 16;
			// The transform's rows (basis row, origin): x and z scaled by the cell, y unscaled.
			d[0] = cell;
			d[1] = 0.0f;
			d[2] = 0.0f;
			d[3] = x0;
			d[4] = 0.0f;
			d[5] = 1.0f;
			d[6] = 0.0f;
			d[7] = 0.0f;
			d[8] = 0.0f;
			d[9] = 0.0f;
			d[10] = cell;
			d[11] = z0;
			d[12] = x0;
			d[13] = z0;
			d[14] = float(pt.level);
			d[15] = 0.0f;
		}
		for (int i = n * 16; i < cap * 16; i++) {
			w[i] = 0.0f;
		}
		rs->multimesh_set_buffer(p_multimesh, values);
		rs->multimesh_set_visible_instances(p_multimesh, n);
	};
	write(set.multimesh[p_which], set.capacity[p_which], split ? plain : p_patches, false);
	rs->instance_geometry_set_shader_parameter(set.instance[p_which], "lod_camera", p_camera);
	if (split) {
		write(set.hole_multimesh[p_which], set.hole_capacity[p_which], holed, true);
		rs->instance_geometry_set_shader_parameter(set.hole_instance[p_which], "lod_camera", p_camera);
		set.hole_patches[p_which] = holed.size();
	}
	set.patches[p_which] = p_patches;
}

void FellowTerrain3D::_process_lod() {
	if (set.instance[0].is_null() || map_w < 2) {
		return;
	}
	if (material_dirty) {
		_update_material();
	}
	RenderingServer *rs = RenderingServer::get_singleton();
	const uint64_t frame = Engine::get_singleton()->get_frames_drawn();
	if (set.pending >= 0) {
		// Shown once its buffer is three drawn frames old: its previous transforms are its current ones by then (the
		// MultiMesh's motion vectors), and the GPU culls it again (decision 0034 skips a MultiMesh written this frame).
		// Without a RenderingDevice (headless, the Compatibility renderer) there are no motion vectors, and no frames
		// may be drawn at all: shown at once.
		if (frame >= set.pending_frame + 3 || set.shown < 0 || rs->get_rendering_device() == nullptr) {
			rs->instance_set_visible(set.instance[set.pending], is_visible_in_tree());
			if (set.hole_instance[set.pending].is_valid()) {
				rs->instance_set_visible(set.hole_instance[set.pending], is_visible_in_tree());
			}
			if (set.shown >= 0) {
				rs->instance_set_visible(set.instance[set.shown], false);
				if (set.hole_instance[set.shown].is_valid()) {
					rs->instance_set_visible(set.hole_instance[set.shown], false);
				}
			}
			set.shown = set.pending;
			set.pending = -1;
			swaps++;
		} else {
			Fellow::request_redraw();
			return;
		}
	}
	Camera3D *cam = _find_camera();
	if (!cam) {
		return;
	}
	const Vector3 c = get_global_transform().affine_inverse().xform(cam->get_global_position());
	if (set.selection_valid && c.distance_squared_to(set.selected_camera) < (0.05f * vertex_spacing) * (0.05f * vertex_spacing)) {
		return;
	}
	const uint64_t t0 = OS::get_singleton()->get_ticks_usec();
	_select(c, scratch);
	last_select_usec = OS::get_singleton()->get_ticks_usec() - t0;
	selections++;
	set.selected_camera = c;
	set.selection_valid = true;
	if (set.shown >= 0 && scratch.size() == set.patches[set.shown].size()) {
		bool same = true;
		for (uint32_t i = 0; i < scratch.size() && same; i++) {
			same = scratch[i] == set.patches[set.shown][i];
		}
		if (same) {
			// The same patches: only the morph's camera moves (the same in both of a frame's vertex passes).
			rs->instance_geometry_set_shader_parameter(set.instance[set.shown], "lod_camera", c);
			if (set.hole_instance[set.shown].is_valid()) {
				rs->instance_geometry_set_shader_parameter(set.hole_instance[set.shown], "lod_camera", c);
			}
			return;
		}
	}
	const int target = set.shown < 0 ? 0 : 1 - set.shown;
	_write_patches(target, scratch, c);
	set.pending = target;
	set.pending_frame = frame;
	if (set.shown < 0) {
		_process_lod(); // nothing shown yet: show it now
	} else {
		Fellow::request_redraw();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Collision

// A collision region's height map shape data: the heights, NaN at holes (decision 0172: Jolt, Godot's 3D physics, has
// no collision in a triangle with a NaN vertex).
Dictionary FellowTerrain3D::_collision_region_data(int p_x0, int p_z0, int p_w, int p_d) const {
	Vector<real_t> h; // the physics servers' heights are real_t (PackedFloat64Array with precision=double)
	h.resize(p_w * p_d);
	real_t *hw = h.ptrw();
	float lo = 1e30f;
	float hi = -1e30f;
	const bool with_holes = hole_count > 0 && !holes.is_empty();
	for (int z = 0; z < p_d; z++) {
		for (int x = 0; x < p_w; x++) {
			const int i = (p_z0 + z) * map_w + p_x0 + x;
			if (with_holes && holes[i]) {
				hw[z * p_w + x] = Math::NaN;
				continue;
			}
			const float v = heights[i];
			hw[z * p_w + x] = v;
			lo = MIN(lo, v);
			hi = MAX(hi, v);
		}
	}
	if (lo > hi) {
		lo = hi = 0.0f; // the whole region a hole
	}
	Dictionary info;
	info["width"] = p_w;
	info["depth"] = p_d;
	info["heights"] = h;
	info["min_height"] = lo;
	info["max_height"] = hi;
	return info;
}

void FellowTerrain3D::_free_collision() {
	PhysicsServer3D *ps = PhysicsServer3D::get_singleton();
	if (body.is_valid()) {
		ps->free_rid(body);
		body = RID();
	}
	for (const RID &s : shapes) {
		ps->free_rid(s);
	}
	shapes.clear();
}

void FellowTerrain3D::_update_collision() {
	_free_collision();
	if (!collision_enabled || map_w < 2 || map_h < 2 || !is_inside_tree()) {
		return;
	}
	PhysicsServer3D *ps = PhysicsServer3D::get_singleton();
	body = ps->body_create();
	ps->body_set_mode(body, PhysicsServer3D::BODY_MODE_STATIC);
	ps->body_attach_object_instance_id(body, get_instance_id());
	ps->body_set_collision_layer(body, collision_layer);
	ps->body_set_collision_mask(body, collision_mask);
	ps->body_set_space(body, get_world_3d()->get_space());
	ps->body_set_state(body, PhysicsServer3D::BODY_STATE_TRANSFORM, get_global_transform());
	// Regions of collision_region_size cells (their edges shared), each a height map shape: scaled by the spacing in x
	// and z, centred on the region.
	const int r = collision_region_size;
	for (int z0 = 0; z0 < map_h - 1; z0 += r) {
		for (int x0 = 0; x0 < map_w - 1; x0 += r) {
			const int w = MIN(r, map_w - 1 - x0) + 1;
			const int d = MIN(r, map_h - 1 - z0) + 1;
			RID shape = ps->heightmap_shape_create();
			ps->shape_set_data(shape, _collision_region_data(x0, z0, w, d));
			Transform3D xf;
			xf.basis.scale(Vector3(vertex_spacing, 1.0f, vertex_spacing));
			xf.origin = Vector3((x0 + (w - 1) * 0.5f) * vertex_spacing, 0.0f, (z0 + (d - 1) * 0.5f) * vertex_spacing);
			ps->body_add_shape(body, shape, xf);
			shapes.push_back(shape);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Foliage (decision 0159): each kind scattered in square cells around the camera. A cell's instances are made once, on a
// worker thread (jittered points on a grid of the kind's density, kept where the layer's weight, the slope and the
// height allow), into a MultiMesh of its own: a cell's buffer is never rewritten (no motion vectors from another
// cell's instances), and the GPU culls its instances one by one beyond the kind's range.

static inline uint32_t _foliage_hash(uint32_t p_a, uint32_t p_b, uint32_t p_c) {
	uint32_t h = p_a * 0x9E3779B1u ^ (p_b + 0x7F4A7C15u) * 0x85EBCA77u ^ (p_c + 0x165667B1u) * 0xC2B2AE3Du;
	h ^= h >> 15;
	h *= 0x2C1B3C6Du;
	h ^= h >> 12;
	h *= 0x297A2D39u;
	h ^= h >> 15;
	return h;
}

static inline float _foliage_u01(uint32_t p_h) {
	return float(p_h >> 8) * (1.0f / 16777216.0f);
}

static inline uint64_t _foliage_key(int p_kind, int p_cx, int p_cz) {
	return (uint64_t(p_kind) << 56) | (uint64_t(uint32_t(p_cx) & 0xFFFFFFFu) << 28) | uint64_t(uint32_t(p_cz) & 0xFFFFFFFu);
}

float FellowTerrain3D::_layer_weight_local(int p_layer, float p_x, float p_z) const {
	const float u = (p_x / vertex_spacing + 0.5f) / float(MAX(1, map_w));
	const float v = (p_z / vertex_spacing + 0.5f) / float(MAX(1, map_h));
	auto sample = [&](int p_map, int p_channel) -> float {
		if (splat_cpu[p_map].is_empty()) {
			return 0.0f;
		}
		const Vector2i sz = splat_cpu_size[p_map];
		const float fx = CLAMP(u * sz.x - 0.5f, 0.0f, float(sz.x - 1));
		const float fz = CLAMP(v * sz.y - 0.5f, 0.0f, float(sz.y - 1));
		const int x0 = int(fx);
		const int z0 = int(fz);
		const int x1 = MIN(x0 + 1, sz.x - 1);
		const int z1 = MIN(z0 + 1, sz.y - 1);
		const float tx = fx - x0;
		const float tz = fz - z0;
		const uint8_t *d = splat_cpu[p_map].ptr();
		const float a = d[(z0 * sz.x + x0) * 4 + p_channel];
		const float b = d[(z0 * sz.x + x1) * 4 + p_channel];
		const float c = d[(z1 * sz.x + x0) * 4 + p_channel];
		const float e = d[(z1 * sz.x + x1) * 4 + p_channel];
		return Math::lerp(Math::lerp(a, b, tx), Math::lerp(c, e, tx), tz) * (1.0f / 255.0f);
	};
	if (p_layer == 0) {
		float sum = 0.0f;
		for (int m = 0; m < 2; m++) {
			for (int ch = 0; ch < 4; ch++) {
				sum += sample(m, ch);
			}
		}
		return MAX(0.0f, 1.0f - sum);
	}
	return sample((p_layer - 1) / 4, (p_layer - 1) % 4);
}

// The cell's copies of the heights and the splat maps (the same arithmetic as _height_local() and
// _layer_weight_local() over the whole maps: the same instances).
float FellowTerrain3D::_cell_height(const FoliageCell &p_cell, float p_x, float p_z) {
	const float fx = p_x / p_cell.spacing;
	const float fz = p_z / p_cell.spacing;
	if (p_cell.map_w < 2 || fx < 0.0f || fz < 0.0f || fx > float(p_cell.map_w - 1) || fz > float(p_cell.map_h - 1)) {
		return Math::NaN;
	}
	const int x = MIN(int(fx), p_cell.map_w - 2);
	const int z = MIN(int(fz), p_cell.map_h - 2);
	const float tx = fx - x;
	const float tz = fz - z;
	const Rect2i &r = p_cell.heights_rect;
	const int lx = CLAMP(x - r.position.x, 0, r.size.x - 2);
	const int lz = CLAMP(z - r.position.y, 0, r.size.y - 2);
	const float *h = p_cell.heights.ptr();
	const float a = h[lz * r.size.x + lx];
	const float b = h[lz * r.size.x + lx + 1];
	const float c = h[(lz + 1) * r.size.x + lx];
	const float d = h[(lz + 1) * r.size.x + lx + 1];
	if (tx + tz <= 1.0f) {
		return a + (b - a) * tx + (c - a) * tz;
	}
	return d + (c - d) * (1.0f - tx) + (b - d) * (1.0f - tz);
}

float FellowTerrain3D::_cell_weight(const FoliageCell &p_cell, int p_layer, float p_x, float p_z) {
	const float u = (p_x / p_cell.spacing + 0.5f) / float(MAX(1, p_cell.map_w));
	const float v = (p_z / p_cell.spacing + 0.5f) / float(MAX(1, p_cell.map_h));
	auto sample = [&](int p_map, int p_channel) -> float {
		if (p_cell.splat[p_map].is_empty()) {
			return 0.0f;
		}
		const Vector2i sz = p_cell.splat_size[p_map];
		const Rect2i &r = p_cell.splat_rect[p_map];
		const float fx = CLAMP(u * sz.x - 0.5f, 0.0f, float(sz.x - 1));
		const float fz = CLAMP(v * sz.y - 0.5f, 0.0f, float(sz.y - 1));
		const int x0 = int(fx);
		const int z0 = int(fz);
		const int x1 = MIN(x0 + 1, sz.x - 1);
		const int z1 = MIN(z0 + 1, sz.y - 1);
		const float tx = fx - x0;
		const float tz = fz - z0;
		const int lx0 = CLAMP(x0 - r.position.x, 0, r.size.x - 1);
		const int lx1 = CLAMP(x1 - r.position.x, 0, r.size.x - 1);
		const int lz0 = CLAMP(z0 - r.position.y, 0, r.size.y - 1);
		const int lz1 = CLAMP(z1 - r.position.y, 0, r.size.y - 1);
		const uint8_t *d = p_cell.splat[p_map].ptr();
		const float a = d[(lz0 * r.size.x + lx0) * 4 + p_channel];
		const float b = d[(lz0 * r.size.x + lx1) * 4 + p_channel];
		const float c = d[(lz1 * r.size.x + lx0) * 4 + p_channel];
		const float e = d[(lz1 * r.size.x + lx1) * 4 + p_channel];
		return Math::lerp(Math::lerp(a, b, tx), Math::lerp(c, e, tx), tz) * (1.0f / 255.0f);
	};
	if (p_layer == 0) {
		float sum = 0.0f;
		for (int m = 0; m < 2; m++) {
			for (int ch = 0; ch < 4; ch++) {
				sum += sample(m, ch);
			}
		}
		return MAX(0.0f, 1.0f - sum);
	}
	return sample((p_layer - 1) / 4, (p_layer - 1) % 4);
}

void FellowTerrain3D::_copy_foliage_data(FoliageCell *p_cell) const {
	FoliageCell &c = *p_cell;
	c.k = foliage_kinds[c.kind];
	// A region's cells on its group's grid (decision 0173): its neighbours' plants not a copy of its own.
	c.grid_offset = Vector2i();
	if (!region_group.is_empty() && is_inside_tree()) {
		const Vector3 o = get_global_transform().origin;
		c.grid_offset = Vector2i(int(Math::round(o.x / c.k.cell)), int(Math::round(o.z / c.k.cell)));
	}
	c.map_w = map_w;
	c.map_h = map_h;
	c.spacing = vertex_spacing;
	// The cell's square (its points lie in it, their neighbours a texel around), two texels more on each side.
	const float cs = c.k.cell;
	const float x0 = c.cx * cs;
	const float z0 = c.cz * cs;
	{
		const Point2i a(int(Math::floor(x0 / vertex_spacing)) - 2, int(Math::floor(z0 / vertex_spacing)) - 2);
		const Point2i b(int(Math::ceil((x0 + cs) / vertex_spacing)) + 3, int(Math::ceil((z0 + cs) / vertex_spacing)) + 3);
		const Rect2i r = Rect2i(a, b - a).intersection(Rect2i(0, 0, map_w, map_h));
		c.heights_rect = r;
		c.heights.resize(MAX(0, r.size.x * r.size.y));
		for (int z = 0; z < r.size.y; z++) {
			memcpy(c.heights.ptr() + z * r.size.x, heights.ptr() + (r.position.y + z) * map_w + r.position.x, sizeof(float) * r.size.x);
		}
		if (hole_count > 0 && !holes.is_empty()) {
			// Decision 0172: a hole's vertex NaN, so that nothing is placed on a triangle touching it.
			for (int z = 0; z < r.size.y; z++) {
				const uint8_t *hr = holes.ptr() + (r.position.y + z) * map_w + r.position.x;
				float *row = c.heights.ptr() + z * r.size.x;
				for (int x = 0; x < r.size.x; x++) {
					if (hr[x]) {
						row[x] = Math::NaN;
					}
				}
			}
		}
	}
	for (int m = 0; m < 2; m++) {
		c.splat_size[m] = splat_cpu_size[m];
		c.splat[m].clear();
		if (splat_cpu[m].is_empty()) {
			continue;
		}
		// The texels the weights are sampled between (as _cell_weight() maps a point), two more on each side.
		const Vector2i sz = splat_cpu_size[m];
		auto texel = [&](float p_metres, int p_texels, int p_map) -> float {
			return (p_metres / vertex_spacing + 0.5f) / float(MAX(1, p_map)) * p_texels - 0.5f;
		};
		const Point2i a(int(Math::floor(texel(x0, sz.x, map_w))) - 2, int(Math::floor(texel(z0, sz.y, map_h))) - 2);
		const Point2i b(int(Math::ceil(texel(x0 + cs, sz.x, map_w))) + 3, int(Math::ceil(texel(z0 + cs, sz.y, map_h))) + 3);
		const Rect2i r = Rect2i(a, b - a).intersection(Rect2i(Point2i(), sz));
		c.splat_rect[m] = r;
		c.splat[m].resize(MAX(0, r.size.x * r.size.y * 4));
		for (int z = 0; z < r.size.y; z++) {
			memcpy(c.splat[m].ptr() + z * r.size.x * 4, splat_cpu[m].ptr() + ((r.position.y + z) * sz.x + r.position.x) * 4, r.size.x * 4);
		}
	}
}

void FellowTerrain3D::_generate_foliage_cell(void *p_cell) {
	FoliageCell *cell = static_cast<FoliageCell *>(p_cell);
	const FoliageKind &k = cell->k;
	const float ex = float(cell->map_w - 1) * cell->spacing;
	const float ez = float(cell->map_h - 1) * cell->spacing;
	const int side = MAX(1, int(Math::ceil(k.cell * Math::sqrt(k.density))));
	const float step = k.cell / float(side);
	const float e = cell->spacing;
	LocalVector<float> out;
	out.reserve(side * side * 6);
	int count = 0;
	for (int j = 0; j < side; j++) {
		for (int i = 0; i < side; i++) {
			const uint32_t gx = uint32_t((cell->cx + cell->grid_offset.x) * side + i);
			const uint32_t gz = uint32_t((cell->cz + cell->grid_offset.y) * side + j);
			const uint32_t h0 = _foliage_hash(k.seed, gx, gz);
			const uint32_t h1 = _foliage_hash(h0, 1, 0);
			const uint32_t h2 = _foliage_hash(h0, 2, 0);
			const float x = cell->cx * k.cell + (float(i) + _foliage_u01(h0)) * step;
			const float z = cell->cz * k.cell + (float(j) + _foliage_u01(h1)) * step;
			if (x < 0.0f || z < 0.0f || x > ex || z > ez) {
				continue;
			}
			const float w = _cell_weight(*cell, k.layer, x, z);
			if (w < k.min_weight) {
				continue;
			}
			// Fewer where the layer's weight is lower: all at weight 1, none at min_weight.
			if (_foliage_u01(h2) > (w - k.min_weight) / MAX(1e-4f, 1.0f - k.min_weight) && w < 0.9999f) {
				continue;
			}
			const float y = _cell_height(*cell, x, z);
			const float hl = _cell_height(*cell, MAX(0.0f, x - e), z);
			const float hr = _cell_height(*cell, MIN(ex, x + e), z);
			const float hd = _cell_height(*cell, x, MAX(0.0f, z - e));
			const float hu = _cell_height(*cell, x, MIN(ez, z + e));
			if (Math::is_nan(y) || Math::is_nan(hl) || Math::is_nan(hr) || Math::is_nan(hd) || Math::is_nan(hu)) {
				continue; // in a hole, or at its edge (decision 0172)
			}
			const Vector3 n = Vector3((hl - hr) / (2.0f * e), 1.0f, (hd - hu) / (2.0f * e)).normalized();
			if (n.y > k.cos_slope_min + 1e-6f || n.y < k.cos_slope_max - 1e-6f || y < k.height_min || y > k.height_max) {
				continue;
			}
			const uint32_t h3 = _foliage_hash(h0, 3, 0);
			const uint32_t h4 = _foliage_hash(h0, 4, 0);
			const float sc = Math::lerp(k.scale_min, k.scale_max, _foliage_u01(h3));
			Basis b;
			if (k.random_yaw) {
				b = Basis(Vector3(0, 1, 0), _foliage_u01(h4) * Math::TAU);
			}
			if (k.align > 0.0f) {
				const Vector3 up = Vector3(0, 1, 0).lerp(n, k.align).normalized();
				b = Basis(Quaternion(Vector3(0, 1, 0), up)) * b;
			}
			b = b * Basis::from_scale(Vector3(sc, sc, sc));
			const Vector3 o(x, y - k.sink * sc, z);
			const float row[12] = { float(b.rows[0].x), float(b.rows[0].y), float(b.rows[0].z), float(o.x), float(b.rows[1].x), float(b.rows[1].y), float(b.rows[1].z), float(o.y), float(b.rows[2].x), float(b.rows[2].y), float(b.rows[2].z), float(o.z) };
			for (int r = 0; r < 12; r++) {
				out.push_back(row[r]);
			}
			count++;
		}
	}
	cell->buffer.resize(out.size());
	if (!out.is_empty()) {
		memcpy(cell->buffer.ptrw(), out.ptr(), out.size() * sizeof(float));
	}
	cell->count = count;
	cell->heights.reset(); // the copies are done with
	cell->splat[0].reset();
	cell->splat[1].reset();
}

void FellowTerrain3D::_foliage_changed() {
	foliage_dirty = true;
}

// Milestone 429 (decision 0587): Compatibility's grass blades (below).
static String _grass_blades_shader_code();
static Ref<ArrayMesh> _grass_blades_mesh(int p_blades);

void FellowTerrain3D::_update_foliage_kinds() {
	foliage_kinds.clear();
	foliage_blade_refs.clear();
	for (int i = 0; i < foliage.size(); i++) {
		Ref<FellowTerrainFoliage> f = foliage[i];
		FoliageKind k;
		if (f.is_valid() && f->get_mesh().is_valid()) {
			k.mesh = f->get_mesh()->get_rid();
			k.layer = f->get_layer();
			k.density = f->get_density();
			k.min_weight = f->get_min_weight();
			k.range = f->get_range();
			k.cell = f->get_effective_cell_size();
			k.cos_slope_min = Math::cos(Math::deg_to_rad(MIN(f->get_slope_min(), f->get_slope_max())));
			k.cos_slope_max = Math::cos(Math::deg_to_rad(MAX(f->get_slope_min(), f->get_slope_max())));
			k.height_min = f->get_height_min();
			k.height_max = f->get_height_max();
			k.scale_min = f->get_scale_min();
			k.scale_max = f->get_scale_max();
			k.random_yaw = f->is_random_yaw();
			k.align = f->get_align_to_normal();
			k.sink = f->get_sink();
			k.shadows = f->is_casting_shadows();
			k.seed = uint32_t(f->get_seed()) * 2654435761u + uint32_t(i) * 40503u + 17u;
			k.fade = MIN(f->get_fade_distance(), k.range);
			// The impostor (decision 0172) takes over from impostor_distance, per instance: only where the renderer draws
			// the instances within their ranges (Forward+'s MultiMesh culling, Mobile's and Compatibility's vertex
			// shaders).
			if (f->get_impostor().is_valid() && f->get_impostor_distance() > 0.0f && f->get_impostor_distance() < k.range && Fellow::instance_ranges()) {
				k.impostor = f->get_impostor()->get_rid();
				k.impostor_distance = f->get_impostor_distance();
				// (Decision 0257: the band neither reaching the ground nor the range's end.)
				k.impostor_fade = MIN(f->get_impostor_fade(), MIN(k.impostor_distance, k.range - k.impostor_distance) * 0.5f);
			}
			// Decision 0422: the blades (FellowStrands draws them: a rendering device's renderer), up to the meshes' or
			// impostors' start; where the renderer applies the meshes' instance ranges, which hide the meshes within the
			// blades' range (Forward+ with MultiMesh culling; Mobile, milestone 385, decision 0542; Compatibility,
			// milestone 429, decision 0587, which draws them as ribbons).
			if (f->get_strand_range() > 0.0f && Fellow::instance_ranges()) {
				k.strand_range = MIN(f->get_strand_range(), k.impostor.is_valid() ? k.impostor_distance : k.range);
				k.strand_band = MIN(k.strand_range * 0.2f, 4.0f);
				k.strand_blades = f->get_strand_blades();
				k.strand_height = f->get_strand_height();
				k.strand_spread = f->get_strand_spread();
				k.strand_width = f->get_strand_width() * 0.001f;
				k.strand_lean = f->get_strand_lean();
				k.strand_bend = f->get_strand_bend();
				k.strand_root_color = f->get_strand_root_color().srgb_to_linear();
				k.strand_tip_color = f->get_strand_tip_color().srgb_to_linear();
				if (FellowWarnings::compatibility()) {
					// Milestone 429 (decision 0587): no strand rasterizer there (no compute shaders): a mesh of the kind's
					// blades for each tuft, with the blades' material.
					const Ref<ArrayMesh> blades = _grass_blades_mesh(MAX(k.strand_blades, 1));
					Ref<ShaderMaterial> material;
					material.instantiate();
					material->set_shader(FellowSharedShaders::shader(_grass_blades_shader_code()));
					material->set_shader_parameter("blade_height", k.strand_height);
					material->set_shader_parameter("tuft_spread", k.strand_spread);
					material->set_shader_parameter("blade_lean", k.strand_lean);
					material->set_shader_parameter("blade_bend", k.strand_bend);
					material->set_shader_parameter("root_width", k.strand_width);
					material->set_shader_parameter("tip_width", k.strand_width * 0.3f);
					material->set_shader_parameter("root_color", Vector3(k.strand_root_color.r, k.strand_root_color.g, k.strand_root_color.b));
					material->set_shader_parameter("tip_color", Vector3(k.strand_tip_color.r, k.strand_tip_color.g, k.strand_tip_color.b));
					material->set_shader_parameter("blade_range", k.strand_range);
					material->set_shader_parameter("blade_band", k.strand_band);
					k.blade_mesh = blades->get_rid();
					k.blade_material = material->get_rid();
					foliage_blade_refs.push_back(blades);
					foliage_blade_refs.push_back(material);
				}
			}
			if (is_inside_tree()) {
				RenderingServer *rs = RenderingServer::get_singleton();
				for (const RID &m : { k.mesh, k.impostor }) {
					if (m.is_null()) {
						continue;
					}
					const RID warm = rs->instance_create2(m, get_world_3d()->get_scenario());
					rs->instance_geometry_set_cast_shadows_setting(warm, k.shadows ? RSE::SHADOW_CASTING_SETTING_ON : RSE::SHADOW_CASTING_SETTING_OFF);
					rs->instance_set_visible(warm, false);
					foliage_warm.push_back(warm);
				}
				if (k.blade_mesh.is_valid()) {
					const RID warm = rs->instance_create2(k.blade_mesh, get_world_3d()->get_scenario());
					rs->instance_geometry_set_material_override(warm, k.blade_material);
					rs->instance_geometry_set_cast_shadows_setting(warm, RSE::SHADOW_CASTING_SETTING_OFF);
					rs->instance_set_visible(warm, false);
					foliage_warm.push_back(warm);
				}
			}
		} else {
			k.density = 0.0f; // no mesh: nothing to scatter
		}
		foliage_kinds.push_back(k);
	}
}

void FellowTerrain3D::_free_foliage_cell(FoliageCell *p_cell) {
	if (p_cell->task != WorkerThreadPool::INVALID_TASK_ID) {
		WorkerThreadPool::get_singleton()->wait_for_task_completion(p_cell->task);
		p_cell->task = WorkerThreadPool::INVALID_TASK_ID;
	}
	RenderingServer *rs = RenderingServer::get_singleton();
	if (p_cell->instance.is_valid()) {
		rs->free_rid(p_cell->instance);
		foliage_instances -= p_cell->count;
	}
	if (p_cell->multimesh.is_valid()) {
		rs->free_rid(p_cell->multimesh);
	}
	if (p_cell->impostor_instance.is_valid()) {
		rs->free_rid(p_cell->impostor_instance);
		foliage_impostor_instances -= p_cell->count;
	}
	if (p_cell->impostor_multimesh.is_valid()) {
		rs->free_rid(p_cell->impostor_multimesh);
	}
	if (p_cell->strand_shadow_instance.is_valid()) {
		rs->free_rid(p_cell->strand_shadow_instance);
	}
	if (p_cell->strands_id != 0) {
		rs->call_on_render_thread(callable_mp_static(&FellowTerrain3D::_rt_strands_free).bind(p_cell->strands_id));
	}
	if (p_cell->blade_instance.is_valid()) {
		rs->free_rid(p_cell->blade_instance);
	}
	if (p_cell->blade_multimesh.is_valid()) {
		rs->free_rid(p_cell->blade_multimesh);
	}
	memdelete(p_cell);
}

void FellowTerrain3D::_clear_foliage(bool p_wait) {
	// The cells' tasks read their own copies: when the data or the kinds change, a cell whose task has not run yet is
	// retired (freed once it has); only leaving the world waits for them.
	for (KeyValue<uint64_t, FoliageCell *> &kv : foliage_cells) {
		FoliageCell *cell = kv.value;
		if (!p_wait && cell->task != WorkerThreadPool::INVALID_TASK_ID && !WorkerThreadPool::get_singleton()->is_task_completed(cell->task)) {
			foliage_retired.push_back(cell);
		} else {
			_free_foliage_cell(cell);
		}
	}
	foliage_cells.clear();
	if (p_wait) {
		for (FoliageCell *cell : foliage_retired) {
			_free_foliage_cell(cell);
		}
		foliage_retired.clear();
	}
	RenderingServer *rs = RenderingServer::get_singleton();
	for (const RID &rid : foliage_warm) {
		rs->free_rid(rid);
	}
	foliage_warm.clear();
	foliage_instances = 0;
	foliage_impostor_instances = 0;
}

void FellowTerrain3D::_make_foliage_cell_visible(FoliageCell *p_cell) {
	p_cell->ready = true;
	if (p_cell->count == 0 || !is_inside_tree()) {
		p_cell->buffer.clear();
		return;
	}
	const FoliageKind &k = foliage_kinds[p_cell->kind];
	RenderingServer *rs = RenderingServer::get_singleton();
	p_cell->multimesh = rs->multimesh_create();
	rs->multimesh_set_mesh(p_cell->multimesh, k.mesh);
	rs->multimesh_allocate_data(p_cell->multimesh, p_cell->count, RSE::MULTIMESH_TRANSFORM_3D, false, false);
	rs->multimesh_set_buffer(p_cell->multimesh, p_cell->buffer);
	const bool impostor = k.impostor.is_valid();
	if (impostor) {
		// The impostors' MultiMesh: the same instances, the impostor's quad (decision 0172).
		p_cell->impostor_multimesh = rs->multimesh_create();
		rs->multimesh_set_mesh(p_cell->impostor_multimesh, k.impostor);
		rs->multimesh_allocate_data(p_cell->impostor_multimesh, p_cell->count, RSE::MULTIMESH_TRANSFORM_3D, false, false);
		rs->multimesh_set_buffer(p_cell->impostor_multimesh, p_cell->buffer);
	}
	const bool strands = k.strand_range > 0.0f;
	if (strands) {
		_make_foliage_cell_strands(p_cell, k);
	}
	p_cell->buffer.clear();
	p_cell->instance = rs->instance_create2(p_cell->multimesh, get_world_3d()->get_scenario());
	rs->instance_set_transform(p_cell->instance, get_global_transform());
	rs->instance_attach_object_instance_id(p_cell->instance, get_instance_id());
	rs->instance_geometry_set_cast_shadows_setting(p_cell->instance, k.shadows ? RSE::SHADOW_CASTING_SETTING_ON : RSE::SHADOW_CASTING_SETTING_OFF);
	rs->instance_set_layer_mask(p_cell->instance, render_layer_mask);
	rs->instance_set_visible(p_cell->instance, is_visible_in_tree());
	// Each instance drawn by the camera up to the kind's range (culled one by one on the GPU, decision 0122's range),
	// shrinking out over its last fade_distance metres (decision 0172) — or up to the impostors, which draw from there.
	rs->fellow_instance_set_instance_range(p_cell->instance, strands ? k.strand_range - k.strand_band * 0.5f : 0.0f, impostor ? k.impostor_distance : k.range, false);
	if (!Fellow::instance_ranges()) {
		// Milestone 383 (decision 0540): without the instances' ranges (Forward+ without MultiMesh culling; Mobile and
		// Compatibility until milestones 384 and 386) the whole cell ends at the range instead, measured from its box's
		// centre as Godot's visibility ranges are: a cell is drawn while some of its instances may be within the range (a
		// side's length beyond it: more than half the cell's diagonal, and its slope).
		rs->instance_geometry_set_visibility_range(p_cell->instance, 0.0f, k.range + k.cell, 0.0f, 0.0f, RSE::VISIBILITY_RANGE_FADE_DISABLED);
	}
	if (strands) {
		// Decision 0422: the meshes come in, dithered, over the band where the blades thin out; within it they only cast
		// the shadows (an instance of the same instances, shadows only). Compatibility applies the instances' ranges in
		// the camera's passes only (decision 0543): there the meshes' instance casts every instance's shadow already.
		rs->fellow_instance_set_instance_range_margins(p_cell->instance, k.strand_band * 0.5f, impostor ? k.impostor_fade : 0.0f);
		if (k.shadows && k.blade_mesh.is_null()) {
			p_cell->strand_shadow_instance = rs->instance_create2(p_cell->multimesh, get_world_3d()->get_scenario());
			rs->instance_set_transform(p_cell->strand_shadow_instance, get_global_transform());
			rs->instance_geometry_set_cast_shadows_setting(p_cell->strand_shadow_instance, RSE::SHADOW_CASTING_SETTING_SHADOWS_ONLY);
			rs->instance_set_layer_mask(p_cell->strand_shadow_instance, render_layer_mask);
			rs->instance_set_visible(p_cell->strand_shadow_instance, is_visible_in_tree());
			rs->fellow_instance_set_instance_range(p_cell->strand_shadow_instance, 0.0f, k.strand_range - k.strand_band * 0.5f, false);
		}
	}
	if (dither_alpha < 1.0f) {
		rs->fellow_instance_set_dither_alpha(p_cell->instance, dither_alpha, dither_other); // decision 0258
	}
	if (k.fade > 0.0f && !impostor) {
		rs->fellow_instance_set_instance_range_fade(p_cell->instance, k.fade);
	}
	if (impostor) {
		p_cell->impostor_instance = rs->instance_create2(p_cell->impostor_multimesh, get_world_3d()->get_scenario());
		rs->instance_set_transform(p_cell->impostor_instance, get_global_transform());
		rs->instance_attach_object_instance_id(p_cell->impostor_instance, get_instance_id());
		rs->instance_geometry_set_cast_shadows_setting(p_cell->impostor_instance, k.shadows ? RSE::SHADOW_CASTING_SETTING_ON : RSE::SHADOW_CASTING_SETTING_OFF);
		rs->instance_set_layer_mask(p_cell->impostor_instance, render_layer_mask);
		rs->instance_set_visible(p_cell->impostor_instance, is_visible_in_tree());
		// The billboard's vertices stay in its box (the impostor's sphere).
		rs->fellow_instance_set_instance_range(p_cell->impostor_instance, k.impostor_distance, k.range, true);
		if (dither_alpha < 1.0f) {
			rs->fellow_instance_set_dither_alpha(p_cell->impostor_instance, dither_alpha, dither_other); // decision 0258
		}
		if (k.fade > 0.0f) {
			rs->fellow_instance_set_instance_range_fade(p_cell->impostor_instance, k.fade);
		}
		if (k.impostor_fade > 0.0f) {
			// Decision 0257: the meshes and the impostors dithered over the band about the distance, each instance by its
			// own distance, the impostors keeping the pixels the meshes leave.
			rs->fellow_instance_set_instance_range_margins(p_cell->instance, strands ? k.strand_band * 0.5f : 0.0f, k.impostor_fade);
			rs->fellow_instance_set_instance_range_margins(p_cell->impostor_instance, k.impostor_fade, 0.0f);
		}
		// Their shadows per cascade, as an HLOD's: the meshes in the cascades starting before the distance, the
		// impostors in those beyond it.
		rs->fellow_instance_set_hlod(p_cell->instance, RenderingServer::FELLOW_HLOD_MEMBER, k.impostor_distance, 0.0f);
		rs->fellow_instance_set_hlod(p_cell->impostor_instance, RenderingServer::FELLOW_HLOD_PROXY, k.impostor_distance, 0.0f);
		foliage_impostor_instances += p_cell->count;
	}
	foliage_instances += p_cell->count;
	Fellow::request_redraw();
}

// Milestone 429 (decision 0587): the grass blades on the Compatibility renderer, which has no strand rasterizer (no
// compute shaders). Each tuft is an instance of a mesh of the kind's blades (a ribbon of 4 segments each: UV.x -1 / +1
// across, UV.y along, UV2.x the blade); its instance's transform holds the tuft's root (origin, world) and its up and
// scale (the Y axis), its custom data the tuft's seed (three bytes: Compatibility keeps custom data in half floats). The
// vertex shader makes each blade as decision 0422's strand_ref() and strand_at() make it, from the same hashes; the
// ribbon is drawn a few pixels wide about the blade's line and the fragment shader gives each pixel the coverage the
// strand rasterizer gives it (the blade's true width box-filtered across at least 1.2 pixels along the screen's minor
// axis), blended over the scene; lit as the strand rasterizer lights the blades (FellowHair3D's ribbons' light model with
// grass's parameters).
static String _grass_blades_shader_code() {
	return String(R"(// FellowEngine FellowTerrain3D's grass blades on Compatibility (milestone 429, decision 0587)
shader_type spatial;
render_mode skip_vertex_transform, cull_disabled, blend_mix, depth_draw_never, fellow_wind;
)") + String(FELLOW_COMPATIBILITY_COLOR_GLSL) +
			String(R"(
uniform float blade_height = 0.35;
uniform float tuft_spread = 0.1;
uniform float blade_lean = 0.35;
uniform float blade_bend = 0.3; // (milestone 434: the wind's WIND_BEND)
uniform float root_width = 0.003;
uniform float tip_width = 0.0009;
uniform vec3 root_color = vec3(0.05, 0.08, 0.02); // linear
uniform vec3 tip_color = vec3(0.2, 0.3, 0.08); // linear
uniform float color_variation = 0.25;
uniform float root_occlusion = 0.7;
uniform float layer_occlusion = 0.3;
uniform float specular_strength = 0.12;
uniform float specular_sharpness = 24.0;
uniform float transmission = 0.8;
uniform float blade_range = 12.0;
uniform float blade_band = 2.4;

varying vec3 blade_tangent;
varying float blade_t;
varying float blade_seed;
varying float blade_across; // the pixels across the blade from its line
varying float blade_width; // its width, pixels
varying float blade_fade; // its tip's and its range's

uint grass_hash(uint x) {
	x ^= x >> 16u;
	x *= 2146121005u;
	x ^= x >> 15u;
	x *= 2221713035u;
	x ^= x >> 16u;
	return x;
}

float grass_rand(inout uint state) {
	state = grass_hash(state + 2654435769u);
	return float(state >> 8u) * (1.0 / 16777216.0);
}

void vertex() {
	vec3 tuft = MODEL_MATRIX[3].xyz;
	vec3 up_scaled = MODEL_MATRIX[1].xyz;
	float scale = length(up_scaled);
	vec3 up = up_scaled / max(scale, 1e-6);
	uint seed = uint(INSTANCE_CUSTOM.x + 0.5) | (uint(INSTANCE_CUSTOM.y + 0.5) << 8u) | (uint(INSTANCE_CUSTOM.z + 0.5) << 16u);
	int blade = int(UV2.x + 0.5);
	// The blade from its tuft's seed: its root in a disc about the tuft's (across its up), its height, its lean.
	uint state = grass_hash(floatBitsToUint(float(seed)) ^ uint(blade * 7919 + 1));
	vec3 side = normalize(cross(up, abs(up.x) < 0.9 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 0.0, 1.0)));
	vec3 side2 = cross(up, side);
	float angle = grass_rand(state) * 6.2831853;
	float radius = sqrt(grass_rand(state)) * tuft_spread * scale;
	vec3 out_dir = side * cos(angle) + side2 * sin(angle);
	vec3 root = tuft + out_dir * radius;
	float height = blade_height * scale * mix(0.55, 1.0, grass_rand(state));
	float lean_angle = grass_rand(state) * 6.2831853;
	vec3 lean_dir = normalize(side * cos(lean_angle) + side2 * sin(lean_angle) + out_dir * 0.8);
	vec3 lean = lean_dir * blade_lean * mix(0.25, 1.0, grass_rand(state));
	grass_rand(state); // (its sway's phase: the wind sways the tuft as one plant here)
	blade_seed = grass_rand(state) * 100.0;
	// Up, leaning quadratically (the stem keeping its length).
	float t = UV.y;
	blade_t = t;
	vec3 bend = lean * height;
	vec3 tw = up * height + 2.0 * bend * t;
	vec3 d = bend * (t * t);
	float drop = 0.5 * dot(d, d) / max(t * height, 0.01);
	vec3 p = root + up * (height * t - drop) + d;
	// Thinning out over the band before the range's end (the meshes coming in there).
	float range_fade = 1.0 - smoothstep(blade_range - blade_band, blade_range, length(root - CAMERA_POSITION_WORLD));
	vec3 pv = (VIEW_MATRIX * vec4(p, 1.0)).xyz;
	vec3 tv = normalize(mat3(VIEW_MATRIX) * tw);
	bool ortho = PROJECTION_MATRIX[3][3] != 0.0;
	vec3 to_eye = ortho ? vec3(0.0, 0.0, 1.0) : normalize(-pv);
	vec3 across = cross(tv, to_eye);
	float sl = length(across);
	across = sl > 1e-5 ? across / sl : vec3(1.0, 0.0, 0.0);
	// (a pixel's size there: Compatibility's projection flips y)
	float pixel = (ortho ? 2.0 : 2.0 * max(-pv.z, 1e-4)) / (abs(PROJECTION_MATRIX[1][1]) * VIEWPORT_SIZE.y);
	float width_px = mix(root_width, tip_width, t) / pixel;
	// Wide enough for the pixels its coverage reaches (its width along the minor axis, 1.2 pixels at least, half a pixel
	// either side); none beyond its range.
	float half_px = range_fade > 0.0 ? 0.75 * width_px + 1.25 : 0.0;
	blade_across = UV.x * half_px;
	blade_width = width_px;
	blade_fade = (1.0 - 0.7 * smoothstep(0.8, 1.0, t)) * range_fade;
	VERTEX = pv + across * (UV.x * half_px * pixel);
	NORMAL = normalize(to_eye - tv * dot(to_eye, tv) + vec3(1e-6));
	TANGENT = tv;
	BINORMAL = across;
	blade_tangent = tv;
	// Milestone 434 (decision 0592): the wind, the pushers and the trampling bend the tuft as one of the wind's plants
	// (render_mode fellow_wind: the tuft's gust and phase, each point by its height in the tuft's space).
	WIND_HEIGHT = blade_height;
	WIND_BEND = blade_bend;
}

void fragment() {
	float v = (fract(sin(blade_seed * 91.3 + 7.1) * 43758.5453) - 0.5) * 2.0 * color_variation;
	vec3 col = clamp(mix(root_color, tip_color, smoothstep(0.0, 0.85, blade_t)) * (1.0 + v), vec3(0.0), vec3(1.0));
	ALBEDO = FELLOW_COLOR_OUT(col);
	vec3 t = normalize(blade_tangent);
	NORMAL = normalize(VIEW - t * dot(VIEW, t) + vec3(1e-6));
	// The coverage: the pixel's offset from the blade's line along the screen's minor axis (the strand rasterizer's rows
	// or columns), the blade's extent there spread over at least 1.2 pixels, its area kept.
	float a = blade_across;
	vec2 g = vec2(dFdx(a), dFdy(a));
	float gm = max(max(abs(g.x), abs(g.y)), 1e-4);
	float m = a / gm;
	float h = 0.5 * blade_width / gm;
	float hh = max(h, 0.6);
	float cov = max(min(0.5, m + hh) - max(-0.5, m - hh), 0.0) * (h / hh);
	ALPHA = min(cov * blade_fade, 0.999);
	ROUGHNESS = 0.6;
	SPECULAR = 0.0;
	float layer = fract(blade_seed * 0.6180339 + 0.31);
	AO = mix(1.0 - root_occlusion, 1.0, smoothstep(0.0, 0.5, blade_t)) * mix(1.0 - layer_occlusion, 1.0, sqrt(layer));
	AO_LIGHT_AFFECT = 0.4;
}

// The strands' light (Kajiya-Kay's diffuse, two specular lobes, light through the blade from behind).
void light() {
	vec3 t = normalize(blade_tangent);
	float tl = dot(t, LIGHT);
	float diffuse = sqrt(max(0.0, 1.0 - tl * tl));
	float wrap = clamp(dot(NORMAL, LIGHT) * 0.5 + 0.5, 0.0, 1.0);
	vec3 lc = LIGHT_COLOR * ATTENUATION;
	DIFFUSE_LIGHT += lc * diffuse * mix(0.25, 1.0, wrap) / PI;
	vec3 h = normalize(LIGHT + VIEW);
	float h1 = dot(t, h);
	float r = pow(sqrt(max(0.0, 1.0 - h1 * h1)), specular_sharpness);
	float trt = pow(sqrt(max(0.0, 1.0 - h1 * h1)), specular_sharpness * 0.25);
	float facing = clamp(dot(NORMAL, LIGHT) * 2.0 + 0.6, 0.0, 1.0);
	SPECULAR_LIGHT += lc * facing * specular_strength * (vec3(r) * 0.025 + ALBEDO * trt * 0.3);
	float back = pow(clamp(dot(-LIGHT, VIEW), 0.0, 1.0), 4.0) * transmission;
	SPECULAR_LIGHT += ALBEDO * LIGHT_COLOR * ATTENUATION * back;
}
)");
}

// Milestone 429: the mesh of a tuft of p_blades blades (shared: it depends on the count alone).
static Ref<ArrayMesh> _grass_blades_mesh(int p_blades) {
	const String key = vformat("fellow_terrain_grass_blades_%d", p_blades);
	Ref<ArrayMesh> mesh = FellowSharedShaders::resource(key);
	if (mesh.is_valid()) {
		return mesh;
	}
	constexpr int SEGMENTS = 4;
	PackedVector3Array vertices;
	PackedVector2Array uvs;
	PackedVector2Array uv2s;
	PackedInt32Array indices;
	vertices.resize(p_blades * (SEGMENTS + 1) * 2);
	uvs.resize(vertices.size());
	uv2s.resize(vertices.size());
	indices.resize(p_blades * SEGMENTS * 6);
	int v = 0;
	int i = 0;
	for (int b = 0; b < p_blades; b++) {
		const int first = v;
		for (int k = 0; k <= SEGMENTS; k++) {
			for (int side = 0; side < 2; side++) {
				vertices.set(v, Vector3());
				uvs.set(v, Vector2(side == 0 ? -1.0f : 1.0f, float(k) / float(SEGMENTS)));
				uv2s.set(v, Vector2(float(b), 0.0f));
				v++;
			}
		}
		for (int k = 0; k < SEGMENTS; k++) {
			const int a = first + k * 2;
			const int quad[6] = { a, a + 1, a + 2, a + 2, a + 1, a + 3 };
			for (int q = 0; q < 6; q++) {
				indices.set(i++, quad[q]);
			}
		}
	}
	Array arrays;
	arrays.resize(Mesh::ARRAY_MAX);
	arrays[Mesh::ARRAY_VERTEX] = vertices;
	arrays[Mesh::ARRAY_TEX_UV] = uvs;
	arrays[Mesh::ARRAY_TEX_UV2] = uv2s;
	arrays[Mesh::ARRAY_INDEX] = indices;
	mesh.instantiate();
	mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
	FellowSharedShaders::store(key, mesh);
	return mesh;
}

// Decision 0422: a cell's instances as tufts of grass blades (FellowStrands): each tuft at its instance's origin, up its
// instance's Y axis, its scale that axis' length (world).
void FellowTerrain3D::_make_foliage_cell_strands(FoliageCell *p_cell, const FoliageKind &p_kind) {
	const int count = p_cell->count;
	if (count <= 0 || p_cell->buffer.size() < count * 12) {
		return;
	}
	const Transform3D xf = get_global_transform();
	PackedByteArray tufts;
	tufts.resize(int64_t(count) * 32);
	float *o = reinterpret_cast<float *>(tufts.ptrw());
	const float *b = p_cell->buffer.ptr();
	AABB box;
	for (int i = 0; i < count; i++) {
		const float *m = b + i * 12;
		// (the root on the ground: the mesh's sink taken back)
		const float local_scale = Vector3(m[1], m[5], m[9]).length();
		const Vector3 origin = xf.xform(Vector3(m[3], m[7] + p_kind.sink * local_scale, m[11]));
		const Vector3 up_scaled = xf.basis.xform(Vector3(m[1], m[5], m[9]));
		const float scale = up_scaled.length();
		const Vector3 up = scale > 1e-6f ? up_scaled / scale : Vector3(0, 1, 0);
		float *d = o + i * 8;
		d[0] = origin.x;
		d[1] = origin.y;
		d[2] = origin.z;
		d[3] = scale;
		d[4] = up.x;
		d[5] = up.y;
		d[6] = up.z;
		d[7] = float(_foliage_hash(p_kind.seed, uint32_t(p_cell->cx * 65537 + i), uint32_t(p_cell->cz)) & 0xffffffu);
		box = i == 0 ? AABB(origin, Vector3()) : box.expand(origin);
	}
	const float reach = (p_kind.strand_height * (1.0f + p_kind.strand_lean) + p_kind.strand_spread) * MAX(p_kind.scale_max, 1.0f);
	box = box.grow(reach);
	RenderingServer *rs = RenderingServer::get_singleton();
	if (p_kind.blade_mesh.is_valid()) {
		// Milestone 429 (decision 0587): Compatibility's blades, a MultiMesh of the tufts (world): each one's transform its
		// root and its up and scale (the Y axis; the others across it), its custom data its seed's three bytes.
		Vector<float> data;
		data.resize(int64_t(count) * 16);
		float *w = data.ptrw();
		for (int i = 0; i < count; i++) {
			const float *d = o + i * 8;
			const Vector3 up(d[4], d[5], d[6]);
			const Vector3 side = up.cross(Math::abs(up.x) < 0.9f ? Vector3(1, 0, 0) : Vector3(0, 0, 1)).normalized();
			const Vector3 axes[3] = { side * d[3], up * d[3], up.cross(side) * d[3] };
			float *m = w + i * 16;
			for (int r = 0; r < 3; r++) {
				m[r * 4 + 0] = axes[0][r];
				m[r * 4 + 1] = axes[1][r];
				m[r * 4 + 2] = axes[2][r];
				m[r * 4 + 3] = d[r];
			}
			const uint32_t seed = uint32_t(d[7]);
			m[12] = float(seed & 255u);
			m[13] = float((seed >> 8) & 255u);
			m[14] = float((seed >> 16) & 255u);
			m[15] = 0.0f;
		}
		p_cell->blade_multimesh = rs->multimesh_create();
		rs->multimesh_set_mesh(p_cell->blade_multimesh, p_kind.blade_mesh);
		rs->multimesh_allocate_data(p_cell->blade_multimesh, count, RSE::MULTIMESH_TRANSFORM_3D, false, true);
		rs->multimesh_set_buffer(p_cell->blade_multimesh, data);
		rs->multimesh_set_custom_aabb(p_cell->blade_multimesh, box);
		p_cell->blade_instance = rs->instance_create2(p_cell->blade_multimesh, get_world_3d()->get_scenario());
		rs->instance_geometry_set_material_override(p_cell->blade_instance, p_kind.blade_material);
		rs->instance_geometry_set_cast_shadows_setting(p_cell->blade_instance, RSE::SHADOW_CASTING_SETTING_OFF);
		rs->instance_set_layer_mask(p_cell->blade_instance, render_layer_mask);
		rs->instance_set_visible(p_cell->blade_instance, is_visible_in_tree());
		// (a cell beyond the blades' range skipped: the distance to its box's centre less half its diagonal)
		rs->instance_geometry_set_visibility_range(p_cell->blade_instance, 0.0f, p_kind.strand_range + box.size.length() * 0.5f, 0.0f, 0.0f, RSE::VISIBILITY_RANGE_FADE_DISABLED);
		return;
	}
	RendererRD::FellowStrands::SetUBO u;
	memset(&u, 0, sizeof(u));
	u.info2[0] = 4; // segments a blade
	u.widths[0] = p_kind.strand_width;
	u.widths[1] = p_kind.strand_width * 0.3f;
	u.widths[2] = 1.0f;
	u.root_color[0] = p_kind.strand_root_color.r;
	u.root_color[1] = p_kind.strand_root_color.g;
	u.root_color[2] = p_kind.strand_root_color.b;
	u.root_color[3] = 0.25f; // colour variation
	u.tip_color[0] = p_kind.strand_tip_color.r;
	u.tip_color[1] = p_kind.strand_tip_color.g;
	u.tip_color[2] = p_kind.strand_tip_color.b;
	u.tip_color[3] = 0.7f; // the roots darker (the blades around them)
	u.spec[0] = 0.0f; // the highlights: dull, broad; light through the blades from behind
	u.spec[1] = 0.12f;
	u.spec[2] = 24.0f;
	u.spec[3] = 0.8f;
	u.shade[0] = 0.3f;
	u.grass[0] = 1;
	u.grass[1] = p_kind.strand_blades;
	u.grass_shape[0] = p_kind.strand_height;
	u.grass_shape[1] = p_kind.strand_spread;
	u.grass_shape[2] = p_kind.strand_lean;
	u.grass_shape[3] = p_kind.strand_bend; // decision 0423: FellowEngine's wind
	u.grass_range[0] = p_kind.strand_range;
	u.grass_range[1] = p_kind.strand_band;
	PackedByteArray params;
	params.resize(sizeof(u));
	memcpy(params.ptrw(), &u, sizeof(u));
	if (p_cell->strands_id == 0) {
		p_cell->strands_id = RendererRD::FellowStrands::allocate_id();
	}
	rs->call_on_render_thread(callable_mp_static(&FellowTerrain3D::_rt_strands_set).bind(p_cell->strands_id, tufts, params, box, uint32_t(render_layer_mask)));
	if (!is_visible_in_tree()) {
		rs->call_on_render_thread(callable_mp_static(&FellowTerrain3D::_rt_strands_visible).bind(p_cell->strands_id, false, uint32_t(render_layer_mask)));
	}
}

void FellowTerrain3D::_rt_strands_set(uint32_t p_id, PackedByteArray p_tufts, PackedByteArray p_params, AABB p_aabb, uint32_t p_layers) {
	RendererRD::FellowStrands *fs = RendererRD::FellowStrands::get_singleton();
	if (!fs || p_params.size() != int64_t(sizeof(RendererRD::FellowStrands::SetUBO))) {
		return;
	}
	RendererRD::FellowStrands::SetUBO u;
	memcpy(&u, p_params.ptr(), sizeof(u));
	fs->set_grass(p_id, p_tufts, u, p_aabb, p_layers);
}

void FellowTerrain3D::_rt_strands_visible(uint32_t p_id, bool p_visible, uint32_t p_layers) {
	if (RendererRD::FellowStrands *fs = RendererRD::FellowStrands::get_singleton_if_exists()) {
		fs->set_grass_visible(p_id, p_visible, p_layers);
	}
}

void FellowTerrain3D::_rt_strands_free(uint32_t p_id) {
	if (RendererRD::FellowStrands *fs = RendererRD::FellowStrands::get_singleton_if_exists()) {
		fs->free_set(p_id);
	}
}

void FellowTerrain3D::_process_foliage(const Vector3 &p_camera) {
	if (foliage_dirty) {
		_clear_foliage(false);
		_update_foliage_kinds();
		foliage_dirty = false;
	}
	if (foliage_kinds.is_empty() || map_w < 2) {
		return;
	}
	foliage_frame++;
	const float ex = float(map_w - 1) * vertex_spacing;
	const float ez = float(map_h - 1) * vertex_spacing;
	int launched = 0;
	for (uint32_t ki = 0; ki < foliage_kinds.size(); ki++) {
		const FoliageKind &k = foliage_kinds[ki];
		if (k.density <= 0.0f) {
			continue;
		}
		const float cs = k.cell;
		const float r = k.range;
		const int x0 = MAX(0, int(Math::floor((p_camera.x - r) / cs)));
		const int x1 = MIN(int(Math::ceil(ex / cs)) - 1, int(Math::floor((p_camera.x + r) / cs)));
		const int z0 = MAX(0, int(Math::floor((p_camera.z - r) / cs)));
		const int z1 = MIN(int(Math::ceil(ez / cs)) - 1, int(Math::floor((p_camera.z + r) / cs)));
		for (int cz = z0; cz <= z1; cz++) {
			for (int cx = x0; cx <= x1; cx++) {
				const float dx = MAX(0.0f, MAX(cx * cs - p_camera.x, p_camera.x - (cx + 1) * cs));
				const float dz = MAX(0.0f, MAX(cz * cs - p_camera.z, p_camera.z - (cz + 1) * cs));
				if (dx * dx + dz * dz > r * r) {
					continue;
				}
				const uint64_t key = _foliage_key(ki, cx, cz);
				FoliageCell **found = foliage_cells.getptr(key);
				FoliageCell *cell = found ? *found : nullptr;
				if (!cell) {
					if (launched >= foliage_cells_per_frame) {
						continue; // next frame
					}
					cell = memnew(FoliageCell);
					cell->kind = ki;
					cell->cx = cx;
					cell->cz = cz;
					_copy_foliage_data(cell);
					cell->task = WorkerThreadPool::get_singleton()->add_native_task(&FellowTerrain3D::_generate_foliage_cell, cell, false, SNAME("FellowTerrain3D foliage"));
					foliage_cells.insert(key, cell);
					launched++;
				}
				cell->seen = foliage_frame;
			}
		}
	}
	LocalVector<uint64_t> dropped;
	for (KeyValue<uint64_t, FoliageCell *> &kv : foliage_cells) {
		FoliageCell *cell = kv.value;
		if (!cell->ready && cell->task != WorkerThreadPool::INVALID_TASK_ID && WorkerThreadPool::get_singleton()->is_task_completed(cell->task)) {
			WorkerThreadPool::get_singleton()->wait_for_task_completion(cell->task);
			cell->task = WorkerThreadPool::INVALID_TASK_ID;
			_make_foliage_cell_visible(cell);
		}
		if (cell->seen != foliage_frame) {
			// Out of range: dropped 15 % beyond it (so that a camera on a cell's edge does not make and free it in turn).
			const FoliageKind &k = foliage_kinds[cell->kind];
			const float cs = k.cell;
			const float dx = MAX(0.0f, MAX(cell->cx * cs - p_camera.x, p_camera.x - (cell->cx + 1) * cs));
			const float dz = MAX(0.0f, MAX(cell->cz * cs - p_camera.z, p_camera.z - (cell->cz + 1) * cs));
			if (dx * dx + dz * dz > k.range * k.range * 1.3225f) {
				dropped.push_back(kv.key);
			}
		}
	}
	for (const uint64_t key : dropped) {
		FoliageCell *cell = foliage_cells[key];
		foliage_cells.erase(key);
		if (cell->task != WorkerThreadPool::INVALID_TASK_ID && !WorkerThreadPool::get_singleton()->is_task_completed(cell->task)) {
			foliage_retired.push_back(cell); // freed once its task has run
		} else {
			_free_foliage_cell(cell);
		}
	}
	for (uint32_t i = 0; i < foliage_retired.size();) {
		FoliageCell *cell = foliage_retired[i];
		if (WorkerThreadPool::get_singleton()->is_task_completed(cell->task)) {
			_free_foliage_cell(cell);
			foliage_retired.remove_at_unordered(i);
		} else {
			i++;
		}
	}
	if (launched > 0) {
		Fellow::request_redraw(); // the editor draws again to see the new cells finished
	}
}

void FellowTerrain3D::set_foliage(const TypedArray<FellowTerrainFoliage> &p_foliage) {
	const Callable cb = callable_mp(this, &FellowTerrain3D::_foliage_changed);
	for (int i = 0; i < foliage.size(); i++) {
		Ref<FellowTerrainFoliage> f = foliage[i];
		if (f.is_valid() && f->is_connected(CoreStringName(changed), cb)) {
			f->disconnect(CoreStringName(changed), cb);
		}
	}
	foliage = p_foliage;
	for (int i = 0; i < foliage.size(); i++) {
		Ref<FellowTerrainFoliage> f = foliage[i];
		if (f.is_valid() && !f->is_connected(CoreStringName(changed), cb)) {
			f->connect(CoreStringName(changed), cb);
		}
	}
	foliage_dirty = true;
}

void FellowTerrain3D::set_foliage_cells_per_frame(int p_cells) {
	foliage_cells_per_frame = CLAMP(p_cells, 1, 256);
}

// ---------------------------------------------------------------------------------------------------------------------
// Editing (decision 0160): brushes over the heights and the splat maps, and the update of only what they touched — the
// heights' CPU copy, the levels' bounds, the normals, the textures (their mips again), the collision shapes and the
// foliage cells over the region.

// The mips over a region of the first, as Image::generate_mipmaps() makes them (the same 2 × 2 box, the same rounding):
// an edited texture is the one a rebuild would make.
template <typename T, int CC>
static void _terrain_mips_region(const Ref<Image> &p_image, const Rect2i &p_rect) {
	const int count = p_image->get_mipmap_count();
	uint8_t *base = p_image->ptrw();
	int w = p_image->get_width();
	int h = p_image->get_height();
	Point2i a = p_rect.position;
	Point2i b = p_rect.position + p_rect.size - Point2i(1, 1);
	for (int m = 1; m <= count; m++) {
		const int dw = MAX(w >> 1, 1);
		const int dh = MAX(h >> 1, 1);
		const int rs = w == 1 ? 0 : 1;
		const int ds = h == 1 ? 0 : w;
		const T *src = reinterpret_cast<const T *>(base + p_image->get_mipmap_offset(m - 1));
		T *dst = reinterpret_cast<T *>(base + p_image->get_mipmap_offset(m));
		a = Point2i(MIN(a.x >> 1, dw - 1), MIN(a.y >> 1, dh - 1));
		b = Point2i(MIN(b.x >> 1, dw - 1), MIN(b.y >> 1, dh - 1));
		for (int y = a.y; y <= b.y; y++) {
			for (int x = a.x; x <= b.x; x++) {
				const T *up = src + (y * 2 * ds + x * 2 * rs) * CC;
				const T *down = up + ds * CC;
				T *out = dst + (y * dw + x) * CC;
				for (int c = 0; c < CC; c++) {
					if constexpr (std::is_same_v<T, float>) {
						out[c] = (up[c] + up[c + rs * CC] + down[c] + down[c + rs * CC]) * 0.25f;
					} else {
						out[c] = T((up[c] + up[c + rs * CC] + down[c] + down[c + rs * CC] + 2) >> 2);
					}
				}
			}
		}
		w = dw;
		h = dh;
	}
}

void FellowTerrain3D::_drop_foliage_in(const Rect2 &p_local) {
	LocalVector<uint64_t> dropped;
	for (KeyValue<uint64_t, FoliageCell *> &kv : foliage_cells) {
		const FoliageCell *c = kv.value;
		const float cs = foliage_kinds[c->kind].cell;
		if (Rect2(c->cx * cs, c->cz * cs, cs, cs).intersects(p_local)) {
			dropped.push_back(kv.key);
		}
	}
	for (const uint64_t key : dropped) {
		FoliageCell *cell = foliage_cells[key];
		foliage_cells.erase(key);
		if (cell->task != WorkerThreadPool::INVALID_TASK_ID && !WorkerThreadPool::get_singleton()->is_task_completed(cell->task)) {
			foliage_retired.push_back(cell);
		} else {
			_free_foliage_cell(cell);
		}
	}
}

void FellowTerrain3D::_update_heights_region(const Rect2i &p_rect) {
	const Rect2i r = p_rect.intersection(Rect2i(0, 0, map_w, map_h));
	if (r.size.x <= 0 || r.size.y <= 0 || heightmap.is_null() || heightmap->get_format() != Image::FORMAT_RF) {
		return;
	}
	// The CPU copy; its range only widens (the boxes stay bounds).
	const float *src = reinterpret_cast<const float *>(heightmap->ptr());
	bool widened = false;
	for (int z = r.position.y; z < r.position.y + r.size.y; z++) {
		for (int x = r.position.x; x < r.position.x + r.size.x; x++) {
			const float v = src[z * map_w + x];
			heights[z * map_w + x] = v;
			if (v < height_min || v > height_max) {
				height_min = MIN(height_min, v);
				height_max = MAX(height_max, v);
				widened = true;
			}
		}
	}
	if (widened && patch_mesh.is_valid()) {
		patch_mesh->set_custom_aabb(AABB(Vector3(0, height_min - 1.0f, 0), Vector3(patch_size, height_max - height_min + 2.0f, patch_size)));
		if (set.shown >= 0) {
			set.patches[set.shown].clear(); // written again (the MultiMesh's bounds with the mesh's)
		}
	}
	// The levels' bounds: the blocks over the region (and their neighbours, whose edges it shares), then their parents.
	if (!minmax.is_empty()) {
		const int p = patch_size;
		Vector2i b0(MAX(0, (r.position.x - 1) / p), MAX(0, (r.position.y - 1) / p));
		Vector2i b1(MIN(minmax_size[0].x - 1, (r.position.x + r.size.x) / p), MIN(minmax_size[0].y - 1, (r.position.y + r.size.y) / p));
		for (int bz = b0.y; bz <= b1.y; bz++) {
			for (int bx = b0.x; bx <= b1.x; bx++) {
				float lo = 1e30f;
				float hi = -1e30f;
				for (int z = bz * p; z <= MIN(map_h - 1, (bz + 1) * p); z++) {
					for (int x = bx * p; x <= MIN(map_w - 1, (bx + 1) * p); x++) {
						lo = MIN(lo, heights[z * map_w + x]);
						hi = MAX(hi, heights[z * map_w + x]);
					}
				}
				minmax[0][bz * minmax_size[0].x + bx] = Vector2(lo, hi);
			}
		}
		for (uint32_t k = 1; k < minmax.size(); k++) {
			b0 = Vector2i(b0.x / 2, b0.y / 2);
			b1 = Vector2i(b1.x / 2, b1.y / 2);
			const Vector2i ps = minmax_size[k - 1];
			for (int z = b0.y; z <= b1.y; z++) {
				for (int x = b0.x; x <= b1.x; x++) {
					Vector2 m(1e30f, -1e30f);
					for (int d = 0; d < 4; d++) {
						const int sx = x * 2 + (d & 1);
						const int sz = z * 2 + (d >> 1);
						if (sx < ps.x && sz < ps.y) {
							const Vector2 &v = minmax[k - 1][sz * ps.x + sx];
							m.x = MIN(m.x, v.x);
							m.y = MAX(m.y, v.y);
						}
					}
					minmax[k][z * minmax_size[k].x + x] = m;
				}
			}
		}
	}
	// The textures: the region in the first mip, the mips again.
	if (height_image.is_valid()) {
		float *hw = reinterpret_cast<float *>(height_image->ptrw());
		for (int z = r.position.y; z < r.position.y + r.size.y; z++) {
			memcpy(hw + z * map_w + r.position.x, heights.ptr() + z * map_w + r.position.x, sizeof(float) * r.size.x);
		}
		_terrain_mips_region<float, 1>(height_image, r);
	}
	if (normal_image.is_valid()) {
		uint8_t *nw = normal_image->ptrw();
		const float inv = 1.0f / (2.0f * vertex_spacing);
		for (int z = MAX(0, r.position.y - 1); z < MIN(map_h, r.position.y + r.size.y + 1); z++) {
			for (int x = MAX(0, r.position.x - 1); x < MIN(map_w, r.position.x + r.size.x + 1); x++) {
				const float hl = heights[z * map_w + MAX(0, x - 1)];
				const float hr = heights[z * map_w + MIN(map_w - 1, x + 1)];
				const float hd = heights[MAX(0, z - 1) * map_w + x];
				const float hu = heights[MIN(map_h - 1, z + 1) * map_w + x];
				Vector3 n((hl - hr) * inv, 1.0f, (hd - hu) * inv);
				n.normalize();
				nw[(z * map_w + x) * 2 + 0] = uint8_t(CLAMP(Math::round((n.x * 0.5f + 0.5f) * 255.0f), 0.0f, 255.0f));
				nw[(z * map_w + x) * 2 + 1] = uint8_t(CLAMP(Math::round((n.z * 0.5f + 0.5f) * 255.0f), 0.0f, 255.0f));
			}
		}
		_terrain_mips_region<uint8_t, 2>(normal_image, r.grow(1).intersection(Rect2i(0, 0, map_w, map_h)));
	}
	_drop_foliage_in(Rect2(Vector2(r.position) * vertex_spacing, Vector2(r.size) * vertex_spacing));
	set.selection_valid = false;
	// The textures and the collision shapes at the frame's end, once for all its edits.
	edit_heights = edit_heights.size.x > 0 ? edit_heights.merge(r) : r;
	_queue_edit_flush();
	// A region's edge (decision 0173): its border normals, and its neighbours' (they read these heights).
	if (region_registered && (r.position.x <= 1 || r.position.y <= 1 || r.position.x + r.size.x >= map_w - 1 || r.position.y + r.size.y >= map_h - 1)) {
		_refresh_border_normals();
		for (const Variant &n : get_region_neighbors()) {
			Object::cast_to<FellowTerrain3D>(n)->_refresh_border_normals();
		}
	}
}

void FellowTerrain3D::_queue_edit_flush() {
	if (!edit_flush_queued) {
		edit_flush_queued = true;
		callable_mp(this, &FellowTerrain3D::_flush_edits).call_deferred();
	}
}

// The texels of p_rect in p_image's mip p_mip, their rows packed.
static Vector<uint8_t> _terrain_mip_texels(const Ref<Image> &p_image, int p_mip, const Rect2i &p_rect) {
	int64_t ofs = 0;
	int64_t size = 0;
	int w = 0;
	int h = 0;
	p_image->get_mipmap_offset_size_and_dimensions(p_mip, ofs, size, w, h);
	const int ps = Image::get_format_pixel_size(p_image->get_format());
	const int row = p_rect.size.x * ps;
	Vector<uint8_t> out;
	out.resize(row * p_rect.size.y);
	const uint8_t *src = p_image->ptr() + ofs;
	uint8_t *dst = out.ptrw();
	for (int y = 0; y < p_rect.size.y; y++) {
		memcpy(dst + y * row, src + (int64_t(p_rect.position.y + y) * w + p_rect.position.x) * ps, row);
	}
	return out;
}

void FellowTerrain3D::_upload_texture(const Ref<ImageTexture> &p_texture, const Ref<Image> &p_image, const Rect2i &p_rect) {
	if (p_texture.is_null() || p_image.is_null()) {
		return;
	}
	const int w = p_image->get_width();
	const int h = p_image->get_height();
	const Rect2i r = p_rect.intersection(Rect2i(0, 0, w, h));
	// The region and the mips over it (the texels _terrain_mips_region() wrote) where the device takes uploads of a
	// region and the region is a small part; else the whole texture, as stock.
	if (r.size.x <= 0 || int64_t(r.size.x) * r.size.y * 4 > int64_t(w) * h || RenderingServer::get_singleton()->get_rendering_device() == nullptr ||
			!GLOBAL_GET_CACHED(bool, "rendering/fellow/streaming/terrain_region_uploads")) {
		p_texture->update(p_image);
		return;
	}
	RenderingServer *rs = RenderingServer::get_singleton();
	const RID rid = p_texture->get_rid();
	Point2i a = r.position;
	Point2i b = r.position + r.size - Point2i(1, 1);
	int mw = w;
	int mh = h;
	const int mips = p_image->has_mipmaps() ? p_image->get_mipmap_count() : 0;
	for (int m = 0; m <= mips; m++) {
		if (m > 0) {
			mw = MAX(mw >> 1, 1);
			mh = MAX(mh >> 1, 1);
			a = Point2i(MIN(a.x >> 1, mw - 1), MIN(a.y >> 1, mh - 1));
			b = Point2i(MIN(b.x >> 1, mw - 1), MIN(b.y >> 1, mh - 1));
		}
		const Rect2i mr(a, b - a + Point2i(1, 1));
		rs->fellow_texture_2d_update_region(rid, m, mr, _terrain_mip_texels(p_image, m, mr));
	}
}

void FellowTerrain3D::_flush_edits() {
	edit_flush_queued = false;
	const uint64_t t0 = OS::get_singleton()->get_ticks_usec();
	const Rect2i r = edit_heights;
	edit_heights = Rect2i();
	// Holes (decision 0172): their texture, and the collision over them (NaN heights).
	const Rect2i hr = edit_holes;
	edit_holes = Rect2i();
	if (hr.size.x > 0 && hole_image.is_valid() && hole_texture.is_valid()) {
		_upload_texture(hole_texture, hole_image, hr);
	}
	const Rect2i cr = hr.size.x > 0 ? (r.size.x > 0 ? r.merge(hr) : hr) : r;
	for (int i = 0; i < 2; i++) {
		if (edit_splat[i] && splat_image[i].is_valid()) {
			_upload_texture(i == 0 ? splat_texture : splat_texture_2, splat_image[i], edit_splat_rect[i]);
			_vt_invalidate_texels(edit_splat_rect[i], splat_cpu_size[i]); // milestone 70: its pages baked again
		}
		edit_splat[i] = false;
		edit_splat_rect[i] = Rect2i();
	}
	Fellow::request_redraw();
	if (cr.size.x <= 0 || map_w < 2) {
		edit_flush_usec = OS::get_singleton()->get_ticks_usec() - t0;
		return;
	}
	if (r.size.x > 0 && height_image.is_valid() && height_texture.is_valid()) {
		_upload_texture(height_texture, height_image, r);
	}
	if (r.size.x > 0 && normal_image.is_valid() && normal_texture.is_valid()) {
		// The normals of the region's edge texels changed too (central differences).
		_upload_texture(normal_texture, normal_image, r.grow(1));
	}
	if (r.size.x > 0 && vt) {
		vt->update_heights(heights.ptr(), map_w, map_h, vertex_spacing, r);
		_vt_invalidate_texels(r.grow(1), Vector2i(map_w, map_h));
	}
	// The collision shapes over the region.
	if (body.is_valid() && !shapes.is_empty()) {
		PhysicsServer3D *ps = PhysicsServer3D::get_singleton();
		const int rs = collision_region_size;
		const int nx = (map_w - 1 + rs - 1) / rs;
		for (int z0 = 0; z0 < map_h - 1; z0 += rs) {
			for (int x0 = 0; x0 < map_w - 1; x0 += rs) {
				const int w = MIN(rs, map_w - 1 - x0) + 1;
				const int d = MIN(rs, map_h - 1 - z0) + 1;
				if (!Rect2i(x0, z0, w, d).intersects(cr)) {
					continue;
				}
				const int index = (z0 / rs) * nx + x0 / rs;
				if (index < int(shapes.size())) {
					ps->shape_set_data(shapes[index], _collision_region_data(x0, z0, w, d));
				}
			}
		}
	}
	edit_flush_usec = OS::get_singleton()->get_ticks_usec() - t0;
}

void FellowTerrain3D::_update_splat_region(int p_map, const Rect2i &p_rect) {
	Ref<Image> src = p_map == 0 ? splat_map : splat_map_2;
	if (src.is_null() || splat_image[p_map].is_null() || splat_cpu[p_map].is_empty()) {
		data_dirty = true; // a new splat map: everything again
		_rebuild_data();
		_update_material();
		return;
	}
	const Vector2i sz = splat_cpu_size[p_map];
	const Rect2i r = p_rect.intersection(Rect2i(Point2i(), sz));
	if (r.size.x <= 0 || r.size.y <= 0) {
		return;
	}
	const uint8_t *sp = src->ptr();
	uint8_t *ip = splat_image[p_map]->ptrw();
	for (int z = r.position.y; z < r.position.y + r.size.y; z++) {
		memcpy(splat_cpu[p_map].ptr() + (z * sz.x + r.position.x) * 4, sp + (z * sz.x + r.position.x) * 4, r.size.x * 4);
		memcpy(ip + (z * sz.x + r.position.x) * 4, sp + (z * sz.x + r.position.x) * 4, r.size.x * 4);
	}
	if (splat_image[p_map]->has_mipmaps()) {
		_terrain_mips_region<uint8_t, 4>(splat_image[p_map], r);
	}
	edit_splat[p_map] = true; // the texture at the frame's end
	edit_splat_rect[p_map] = edit_splat_rect[p_map].size.x > 0 ? edit_splat_rect[p_map].merge(r) : r;
	_queue_edit_flush();
	// In the terrain's metres: the splat map is stretched over it.
	const Vector2 scale = Vector2(float(map_w) / sz.x, float(map_h) / sz.y) * vertex_spacing;
	_drop_foliage_in(Rect2(Vector2(r.position) * scale - Vector2(0.5f, 0.5f) * vertex_spacing, Vector2(r.size) * scale));
}

// ---------------------------------------------------------------------------------------------------------------------
// Regions (decision 0173): the terrains of a region group are tiles of one height field, each in its own streaming cell.
// Neighbours (the same spacing, axis-aligned, edge to edge) share their edge texels. The shader draws a region's border
// vertices from the exact heights (not the mips, which see one side only); the border normals are made from the
// neighbours' heights when they are in the tree; the brushes reach the regions under them and make the shared edges
// equal; the foliage is scattered on the group's grid.

HashMap<StringName, LocalVector<FellowTerrain3D *>> FellowTerrain3D::region_groups;

FellowTerrain3D *FellowTerrain3D::_region_neighbor(int p_dx, int p_dz) const {
	if (!region_registered || map_w < 2) {
		return nullptr;
	}
	const LocalVector<FellowTerrain3D *> *list = region_groups.getptr(region_group);
	if (!list) {
		return nullptr;
	}
	const Transform3D inv = get_global_transform().affine_inverse();
	const float ex = float(map_w - 1) * vertex_spacing;
	const float ez = float(map_h - 1) * vertex_spacing;
	const float eps = 0.01f * vertex_spacing;
	for (FellowTerrain3D *t : *list) {
		if (t == this || t->map_w < 2 || Math::abs(t->vertex_spacing - vertex_spacing) > 1e-5f) {
			continue;
		}
		const Vector3 o = inv.xform(t->get_global_transform().origin);
		const float tex = float(t->map_w - 1) * t->vertex_spacing;
		const float tez = float(t->map_h - 1) * t->vertex_spacing;
		const bool x_ok = p_dx == 0 ? Math::abs(o.x) < eps : (p_dx > 0 ? Math::abs(o.x - ex) < eps : Math::abs(o.x + tex) < eps);
		const bool z_ok = p_dz == 0 ? Math::abs(o.z) < eps : (p_dz > 0 ? Math::abs(o.z - ez) < eps : Math::abs(o.z + tez) < eps);
		if (x_ok && z_ok && Math::abs(o.y) < eps) {
			return t;
		}
	}
	return nullptr;
}

Vector2 FellowTerrain3D::_region_global_xz(int p_x, int p_z) const {
	const Vector3 g = get_global_transform().xform(Vector3(p_x * vertex_spacing, 0.0f, p_z * vertex_spacing));
	return Vector2(g.x, g.z);
}

void FellowTerrain3D::_region_neighbors(RegionNeighbors &r_nb) const {
	const Transform3D xf = get_global_transform();
	for (int dz = -1; dz <= 1; dz++) {
		for (int dx = -1; dx <= 1; dx++) {
			const FellowTerrain3D *n = (dx || dz) ? _region_neighbor(dx, dz) : nullptr;
			r_nb.n[dz + 1][dx + 1] = n;
			if (n) {
				r_nb.to[dz + 1][dx + 1] = n->get_global_transform().affine_inverse() * xf;
			}
		}
	}
}

float FellowTerrain3D::_region_height(int p_x, int p_z, const RegionNeighbors &p_nb) const {
	const int cx = CLAMP(p_x, 0, map_w - 1);
	const int cz = CLAMP(p_z, 0, map_h - 1);
	if (cx == p_x && cz == p_z) {
		return heights[p_z * map_w + p_x];
	}
	const int dx = p_x < 0 ? -1 : (p_x > map_w - 1 ? 1 : 0);
	const int dz = p_z < 0 ? -1 : (p_z > map_h - 1 ? 1 : 0);
	const FellowTerrain3D *n = p_nb.n[dz + 1][dx + 1];
	if (n) {
		// The texel in the neighbour's map (its first texel is our last along a shared edge).
		const Vector3 l = p_nb.to[dz + 1][dx + 1].xform(Vector3(p_x * vertex_spacing, 0.0f, p_z * vertex_spacing));
		const int nx = int(Math::round(l.x / n->vertex_spacing));
		const int nz = int(Math::round(l.z / n->vertex_spacing));
		if (nx >= 0 && nz >= 0 && nx < n->map_w && nz < n->map_h && !n->heights.is_empty()) {
			return n->heights[nz * n->map_w + nx];
		}
	}
	return heights[cz * map_w + cx];
}

void FellowTerrain3D::_refresh_border_normals(int p_dx, int p_dz) {
	if (map_w < 2 || normal_image.is_null() || heights.is_empty()) {
		return;
	}
	uint8_t *nw = normal_image->ptrw();
	const float inv = 1.0f / (2.0f * vertex_spacing);
	RegionNeighbors nb;
	_region_neighbors(nb);
	auto normal_at = [&](int p_x, int p_z) {
		const float hl = _region_height(p_x - 1, p_z, nb);
		const float hr = _region_height(p_x + 1, p_z, nb);
		const float hd = _region_height(p_x, p_z - 1, nb);
		const float hu = _region_height(p_x, p_z + 1, nb);
		Vector3 n((hl - hr) * inv, 1.0f, (hd - hu) * inv);
		n.normalize();
		nw[(p_z * map_w + p_x) * 2 + 0] = uint8_t(CLAMP(Math::round((n.x * 0.5f + 0.5f) * 255.0f), 0.0f, 255.0f));
		nw[(p_z * map_w + p_x) * 2 + 1] = uint8_t(CLAMP(Math::round((n.z * 0.5f + 0.5f) * 255.0f), 0.0f, 255.0f));
	};
	// A border texel's normal reads its four direct neighbours' heights: a neighbour across an edge changes that edge
	// only (milestone 69: the eight neighbours of a region entering refreshed all their borders, uploads included).
	if (p_dx != 0 && p_dz != 0) {
		return; // a diagonal neighbour: no normal reads its heights
	}
	const bool all = p_dx == 0 && p_dz == 0;
	LocalVector<Rect2i> strips;
	if (all || p_dz < 0) {
		strips.push_back(Rect2i(0, 0, map_w, 1));
	}
	if (all || p_dz > 0) {
		strips.push_back(Rect2i(0, map_h - 1, map_w, 1));
	}
	if (all || p_dx < 0) {
		strips.push_back(Rect2i(0, 0, 1, map_h));
	}
	if (all || p_dx > 0) {
		strips.push_back(Rect2i(map_w - 1, 0, 1, map_h));
	}
	for (const Rect2i &s : strips) {
		for (int z = s.position.y; z < s.position.y + s.size.y; z++) {
			for (int x = s.position.x; x < s.position.x + s.size.x; x++) {
				normal_at(x, z);
			}
		}
	}
	for (const Rect2i &s : strips) {
		_vt_invalidate_texels(s.grow(1), Vector2i(map_w, map_h)); // milestone 70
		_terrain_mips_region<uint8_t, 2>(normal_image, s);
		if (normal_texture.is_valid()) {
			_upload_texture(normal_texture, normal_image, s);
		}
	}
	Fellow::request_redraw();
}

void FellowTerrain3D::_region_register() {
	if (region_registered || region_group.is_empty() || !is_inside_tree()) {
		return;
	}
	if (!region_groups.has(region_group)) {
		region_groups.insert(region_group, LocalVector<FellowTerrain3D *>());
	}
	region_groups[region_group].push_back(this);
	region_registered = true;
	_region_neighbors_changed();
	for (int dz = -1; dz <= 1; dz++) {
		for (int dx = -1; dx <= 1; dx++) {
			if ((dx == 0) == (dz == 0)) {
				continue; // itself, or a diagonal neighbour (no normal of its reads this region's heights)
			}
			if (FellowTerrain3D *n = _region_neighbor(dx, dz)) {
				n->_region_neighbors_changed(-dx, -dz); // its border facing this region
			}
		}
	}
}

void FellowTerrain3D::_region_unregister() {
	if (!region_registered) {
		return;
	}
	LocalVector<FellowTerrain3D *> neighbors;
	LocalVector<Vector2i> sides;
	for (int dz = -1; dz <= 1; dz++) {
		for (int dx = -1; dx <= 1; dx++) {
			if ((dx == 0) == (dz == 0)) {
				continue; // itself, or a diagonal neighbour (no normal of its reads this region's heights)
			}
			if (FellowTerrain3D *n = _region_neighbor(dx, dz)) {
				neighbors.push_back(n);
				sides.push_back(Vector2i(-dx, -dz));
			}
		}
	}
	LocalVector<FellowTerrain3D *> *list = region_groups.getptr(region_group);
	if (list) {
		list->erase(this);
		if (list->is_empty()) {
			region_groups.erase(region_group);
		}
	}
	region_registered = false;
	for (uint32_t i = 0; i < neighbors.size(); i++) {
		neighbors[i]->_region_neighbors_changed(sides[i].x, sides[i].y); // their edge from their own heights again
	}
}

void FellowTerrain3D::_region_neighbors_changed(int p_dx, int p_dz) {
	if (!data_dirty) {
		_refresh_border_normals(p_dx, p_dz);
	}
}

template <typename F>
void FellowTerrain3D::_region_each_touched(const Vector3 &p_global, float p_radius, F p_edit) {
	const LocalVector<FellowTerrain3D *> *list = region_groups.getptr(region_group);
	if (!list) {
		return;
	}
	LocalVector<FellowTerrain3D *> others;
	others.reserve(list->size());
	for (FellowTerrain3D *t : *list) {
		others.push_back(t); // a copy: an edit does not change the group, but be safe
	}
	for (FellowTerrain3D *t : others) {
		if (t == this || t->map_w < 2) {
			continue;
		}
		const AABB box = t->get_global_transform().xform(t->get_aabb());
		const Rect2 r(box.position.x - p_radius, box.position.z - p_radius, box.size.x + 2.0f * p_radius, box.size.z + 2.0f * p_radius);
		if (!r.has_point(Vector2(p_global.x, p_global.z))) {
			continue;
		}
		t->region_forwarding = true;
		p_edit(t);
		t->region_forwarding = false;
	}
}

void FellowTerrain3D::_sync_region_edges(const Vector3 &p_global, float p_radius) {
	// Each border texel under the brush: the regions holding its vertex take the mean of their heights (the smoothing
	// brush sees each region's own side; the others give the same height everywhere).
	Vector2 c;
	float rr = 0.0f;
	const Rect2i r = _brush_texels(p_global, p_radius + 2.0f * vertex_spacing, c, rr);
	if (r.size.x <= 0 || r.size.y <= 0) {
		return;
	}
	FellowTerrain3D *nb[3][3] = {};
	for (int dz = -1; dz <= 1; dz++) {
		for (int dx = -1; dx <= 1; dx++) {
			nb[dz + 1][dx + 1] = (dx || dz) ? _region_neighbor(dx, dz) : this;
		}
	}
	HashMap<FellowTerrain3D *, Rect2i> changed;
	for (int z = r.position.y; z < r.position.y + r.size.y; z++) {
		for (int x = r.position.x; x < r.position.x + r.size.x; x++) {
			if (x != 0 && z != 0 && x != map_w - 1 && z != map_h - 1) {
				continue;
			}
			const Vector3 g = get_global_transform().xform(Vector3(x * vertex_spacing, 0.0f, z * vertex_spacing));
			FellowTerrain3D *holders[9];
			Vector2i texels[9];
			int count = 0;
			float sum = 0.0f;
			for (int i = 0; i < 9; i++) {
				FellowTerrain3D *t = nb[i / 3][i % 3];
				if (!t || t->heightmap.is_null() || t->heights.is_empty()) {
					continue;
				}
				const Vector3 l = t->get_global_transform().affine_inverse().xform(g);
				const int tx = int(Math::round(l.x / t->vertex_spacing));
				const int tz = int(Math::round(l.z / t->vertex_spacing));
				if (tx < 0 || tz < 0 || tx >= t->map_w || tz >= t->map_h || Math::abs(l.x - tx * t->vertex_spacing) > 0.01f * t->vertex_spacing || Math::abs(l.z - tz * t->vertex_spacing) > 0.01f * t->vertex_spacing) {
					continue;
				}
				holders[count] = t;
				texels[count] = Vector2i(tx, tz);
				sum += t->heights[tz * t->map_w + tx];
				count++;
			}
			if (count < 2) {
				continue;
			}
			const float mean = sum / count;
			for (int i = 0; i < count; i++) {
				FellowTerrain3D *t = holders[i];
				const Vector2i p = texels[i];
				if (t->heights[p.y * t->map_w + p.x] == mean) {
					continue;
				}
				t->_make_heightmap_editable();
				reinterpret_cast<float *>(t->heightmap->ptrw())[p.y * t->map_w + p.x] = mean;
				Rect2i *rect = changed.getptr(t);
				if (rect) {
					*rect = rect->expand(p).expand(p + Vector2i(1, 1));
				} else {
					changed.insert(t, Rect2i(p, Vector2i(1, 1)));
				}
			}
		}
	}
	for (KeyValue<FellowTerrain3D *, Rect2i> &kv : changed) {
		kv.key->_update_heights_region(kv.value);
	}
}

void FellowTerrain3D::set_region_group(const StringName &p_group) {
	if (p_group == region_group) {
		return;
	}
	_region_unregister();
	region_group = p_group;
	material_dirty = true;
	foliage_dirty = true; // scattered on the group's grid
	if (is_inside_tree()) {
		_region_register();
	}
	update_configuration_warnings();
}

Array FellowTerrain3D::get_region_neighbors() const {
	Array out;
	for (int dz = -1; dz <= 1; dz++) {
		for (int dx = -1; dx <= 1; dx++) {
			if (FellowTerrain3D *n = (dx || dz) ? _region_neighbor(dx, dz) : nullptr) {
				out.push_back(n);
			}
		}
	}
	return out;
}

Array FellowTerrain3D::split_into_regions(int p_region_quads, const String &p_directory, Node *p_streamer) {
	Array made;
	_ensure_data();
	ERR_FAIL_COND_V_MSG(map_w < 2 || map_h < 2, made, "The terrain has no heightmap to split.");
	ERR_FAIL_COND_V_MSG(p_region_quads < patch_size, made, vformat("A region must have at least patch_size (%d) quads a side.", patch_size));
	// A region's side: patch_size << k quads, so that its quadtree is a subtree of the whole's (the same levels of detail
	// along the shared edges).
	int quads = patch_size;
	while (quads * 2 <= p_region_quads && quads < 65536) {
		quads *= 2;
	}
	if (quads != p_region_quads) {
		WARN_PRINT(vformat("FellowTerrain3D: regions of %d quads (a power-of-two multiple of patch_size), not %d.", quads, p_region_quads));
	}
	const StringName group = region_group.is_empty() ? StringName(String(get_name())) : region_group;
	Node3D *streamer = Object::cast_to<Node3D>(p_streamer);
	if (streamer) {
		const Error dir_err = DirAccess::make_dir_recursive_absolute(p_directory);
		ERR_FAIL_COND_V_MSG(dir_err != OK && dir_err != ERR_ALREADY_EXISTS, made, vformat("Cannot create the directory \"%s\".", p_directory));
	}
	const int nx = (map_w - 1 + quads - 1) / quads;
	const int nz = (map_h - 1 + quads - 1) / quads;
	// The splat maps at the heights' size (a region's texels the same vertices).
	Ref<Image> splats[2];
	for (int m = 0; m < 2; m++) {
		const Ref<Image> &s = m == 0 ? splat_map : splat_map_2;
		if (s.is_valid() && !s->is_empty()) {
			Ref<Image> c = s->duplicate();
			if (c->is_compressed()) {
				c->decompress();
			}
			c->clear_mipmaps();
			c->convert(Image::FORMAT_RGBA8);
			if (c->get_size() != Vector2i(map_w, map_h)) {
				c->resize(map_w, map_h, Image::INTERPOLATE_BILINEAR);
			}
			splats[m] = c;
		}
	}
	const Transform3D xf = get_global_transform();
	const int side = quads + 1;
	for (int rz = 0; rz < nz; rz++) {
		for (int rx = 0; rx < nx; rx++) {
			const int x0 = rx * quads;
			const int z0 = rz * quads;
			// Heights, padded beyond the map with its edge (those vertices holes: the regions all the same size).
			Vector<uint8_t> hdata;
			hdata.resize(side * side * sizeof(float));
			float *hw = reinterpret_cast<float *>(hdata.ptrw());
			Vector<uint8_t> holes_data;
			holes_data.resize(side * side);
			uint8_t *ow = holes_data.ptrw();
			bool any_hole = false;
			for (int z = 0; z < side; z++) {
				for (int x = 0; x < side; x++) {
					const int sx = MIN(x0 + x, map_w - 1);
					const int sz = MIN(z0 + z, map_h - 1);
					hw[z * side + x] = heights[sz * map_w + sx];
					const bool pad = x0 + x > map_w - 1 || z0 + z > map_h - 1;
					const bool hole = pad || (!holes.is_empty() && holes[sz * map_w + sx]);
					ow[z * side + x] = hole ? 255 : 0;
					any_hole = any_hole || hole;
				}
			}
			FellowTerrain3D *t = memnew(FellowTerrain3D);
			t->set_name(vformat("%s_r%d_%d", String(get_name()), rx, rz));
			t->vertex_spacing = vertex_spacing;
			t->patch_size = patch_size;
			t->lod_distance = lod_distance;
			t->morph_ratio = morph_ratio;
			t->height_blend = height_blend;
			t->macro_variation = macro_variation;
			t->cast_shadows = cast_shadows;
			t->render_layer_mask = render_layer_mask;
			t->collision_enabled = collision_enabled;
			t->collision_layer = collision_layer;
			t->collision_mask = collision_mask;
			t->collision_region_size = collision_region_size;
			t->foliage_cells_per_frame = foliage_cells_per_frame;
			t->set_layers(layers);
			t->set_foliage(foliage);
			t->region_group = group;
			t->heightmap = Image::create_from_data(side, side, false, Image::FORMAT_RF, hdata);
			if (any_hole) {
				t->hole_map = Image::create_from_data(side, side, false, Image::FORMAT_L8, holes_data);
			}
			for (int m = 0; m < 2; m++) {
				if (splats[m].is_valid()) {
					Ref<Image> crop = Image::create_empty(side, side, false, Image::FORMAT_RGBA8);
					crop->blit_rect(splats[m], Rect2i(x0, z0, side, side), Point2i());
					// Beyond the map: its edge (blit_rect leaves those texels empty).
					for (int z = 0; z < side; z++) {
						for (int x = 0; x < side; x++) {
							if (x0 + x > map_w - 1 || z0 + z > map_h - 1) {
								crop->set_pixel(x, z, splats[m]->get_pixel(MIN(x0 + x, map_w - 1), MIN(z0 + z, map_h - 1)));
							}
						}
					}
					if (m == 0) {
						t->splat_map = crop;
					} else {
						t->splat_map_2 = crop;
					}
				}
			}
			t->data_dirty = true;
			const Transform3D region_global = xf * Transform3D(Basis(), Vector3(x0 * vertex_spacing, 0.0f, z0 * vertex_spacing));
			const AABB region_box(Vector3(0, height_min, 0), Vector3(quads * vertex_spacing, MAX(height_max - height_min, 0.01f), quads * vertex_spacing));
			if (!streamer) {
				// Beside this terrain, in its parent.
				Node *parent = get_parent();
				ERR_FAIL_NULL_V(parent, made);
				parent->add_child(t, true);
				t->set_global_transform(region_global);
				if (get_owner()) {
					t->set_owner(get_owner());
				}
				made.push_back(t);
				continue;
			}
			// Into a streaming cell of the streamer: the region saved as the cell's scene, at the region's centre.
			const Transform3D streamer_global = streamer->get_global_transform();
			const Vector3 centre_local = streamer_global.affine_inverse().xform(region_global.xform(region_box.get_center()));
			const Vector3 centre(centre_local.x, 0.0f, centre_local.z);
			const Transform3D cell_global = streamer_global * Transform3D(Basis(), centre);
			t->set_transform(cell_global.affine_inverse() * region_global);
			Ref<PackedScene> scene;
			scene.instantiate();
			const Error pack_err = scene->pack(t);
			const String path = p_directory.path_join(String(t->get_name()) + ".scn");
			const Error save_err = pack_err == OK ? ResourceSaver::save(scene, path) : pack_err;
			const AABB cell_box = (cell_global.affine_inverse() * region_global).xform(region_box);
			memdelete(t);
			ERR_CONTINUE_MSG(save_err != OK, vformat("Cannot save the region \"%s\" (error %d).", path, int(save_err)));
			Node3D *cell = Object::cast_to<Node3D>(ClassDB::instantiate("FellowStreamingCell3D"));
			ERR_FAIL_NULL_V(cell, made);
			cell->set_name(vformat("Region_%d_%d", rx, rz));
			cell->set("scene_path", path);
			cell->set("bounds", cell_box.grow(0.01f));
			streamer->add_child(cell, true);
			cell->set_transform(Transform3D(Basis(), centre));
			if (streamer->get_owner()) {
				cell->set_owner(streamer->get_owner());
			} else if (get_owner()) {
				cell->set_owner(get_owner());
			}
			made.push_back(cell);
		}
	}
	return made;
}

Rect2i FellowTerrain3D::_brush_texels(const Vector3 &p_global, float p_radius, Vector2 &r_centre, float &r_radius) const {
	const Transform3D xf = is_inside_tree() ? get_global_transform() : get_transform();
	const Vector3 l = xf.affine_inverse().xform(p_global);
	r_centre = Vector2(l.x, l.z) / vertex_spacing;
	r_radius = MAX(0.5f, p_radius / vertex_spacing);
	const Point2i a(int(Math::floor(r_centre.x - r_radius)), int(Math::floor(r_centre.y - r_radius)));
	const Point2i b(int(Math::ceil(r_centre.x + r_radius)), int(Math::ceil(r_centre.y + r_radius)));
	return Rect2i(a, b - a + Point2i(1, 1)).intersection(Rect2i(0, 0, map_w, map_h));
}

static inline float _brush_falloff(float p_d) {
	const float t = 1.0f - p_d * p_d;
	return t <= 0.0f ? 0.0f : t * t;
}

void FellowTerrain3D::sculpt(const Vector3 &p_global, float p_radius, float p_strength, SculptMode p_mode, float p_target_height) {
	_sculpt_local(p_global, p_radius, p_strength, p_mode, p_target_height);
	if (region_registered && !region_forwarding) {
		// Decision 0173: the brush on the group's other regions under it, then their shared edges made equal.
		_region_each_touched(p_global, p_radius, [&](FellowTerrain3D *p_t) { p_t->_sculpt_local(p_global, p_radius, p_strength, p_mode, p_target_height); });
		_sync_region_edges(p_global, p_radius);
	}
}

void FellowTerrain3D::_sculpt_local(const Vector3 &p_global, float p_radius, float p_strength, SculptMode p_mode, float p_target_height) {
	_ensure_data();
	if (map_w < 2 || heightmap.is_null()) {
		return;
	}
	_make_heightmap_editable();
	Vector2 c;
	float rr;
	const Rect2i r = _brush_texels(p_global, p_radius, c, rr);
	if (r.size.x <= 0 || r.size.y <= 0) {
		return;
	}
	float *h = reinterpret_cast<float *>(heightmap->ptrw());
	const float a = CLAMP(p_strength, 0.0f, 1.0f);
	for (int z = r.position.y; z < r.position.y + r.size.y; z++) {
		for (int x = r.position.x; x < r.position.x + r.size.x; x++) {
			const float w = _brush_falloff(Vector2(x, z).distance_to(c) / rr);
			if (w <= 0.0f) {
				continue;
			}
			float &v = h[z * map_w + x];
			switch (p_mode) {
				case SCULPT_RAISE:
					v += p_strength * w;
					break;
				case SCULPT_LOWER:
					v -= p_strength * w;
					break;
				case SCULPT_SMOOTH: {
					// The neighbours' mean before this dab (the CPU copy is updated after).
					float sum = 0.0f;
					int n = 0;
					for (int dz = -1; dz <= 1; dz++) {
						for (int dx = -1; dx <= 1; dx++) {
							const int sx = CLAMP(x + dx, 0, map_w - 1);
							const int sz = CLAMP(z + dz, 0, map_h - 1);
							sum += heights[sz * map_w + sx];
							n++;
						}
					}
					v = Math::lerp(v, sum / n, a * w);
				} break;
				case SCULPT_FLATTEN:
					v = Math::lerp(v, p_target_height, a * w);
					break;
			}
		}
	}
	_update_heights_region(r);
}

void FellowTerrain3D::paint(const Vector3 &p_global, float p_radius, int p_layer, float p_strength) {
	_paint_local(p_global, p_radius, p_layer, p_strength);
	if (region_registered && !region_forwarding) {
		_region_each_touched(p_global, p_radius, [&](FellowTerrain3D *p_t) { p_t->_paint_local(p_global, p_radius, p_layer, p_strength); });
	}
}

void FellowTerrain3D::_paint_local(const Vector3 &p_global, float p_radius, int p_layer, float p_strength) {
	_ensure_data();
	if (map_w < 2 || p_layer < 0 || p_layer >= MAX_LAYERS) {
		return;
	}
	// Both splat maps as RGBA8 at the heights' resolution when there are none yet (and the second only when a layer
	// above 4 is painted, or it has one).
	bool created[2] = {};
	for (int m = 0; m < 2; m++) {
		Ref<Image> &img = m == 0 ? splat_map : splat_map_2;
		if (img.is_null() || img->is_empty()) {
			if (m == 1 && p_layer < 5) {
				continue;
			}
			img = Image::create_empty(map_w, map_h, false, Image::FORMAT_RGBA8);
			img->fill(Color(0, 0, 0, 0));
			created[m] = true;
		} else if (img->get_format() != Image::FORMAT_RGBA8 || img->has_mipmaps() || (m == 1 && img->get_size() != splat_map->get_size())) {
			Ref<Image> c = img->duplicate();
			if (c->is_compressed()) {
				c->decompress();
			}
			c->clear_mipmaps();
			c->convert(Image::FORMAT_RGBA8);
			if (m == 1 && c->get_size() != splat_map->get_size()) {
				c->resize(splat_map->get_width(), splat_map->get_height(), Image::INTERPOLATE_BILINEAR);
			}
			img = c;
			created[m] = true;
		}
	}
	if (created[0] || created[1]) {
		// The weights are those the terrain had (none is the base layer everywhere; a conversion keeps them): only the
		// splat maps' copies and textures are made, the foliage kept (a rebuild would wait for its tasks).
		if (data_dirty) {
			_rebuild_data();
		} else {
			for (int m = 0; m < 2; m++) {
				if (created[m]) {
					_build_splat(m);
				}
			}
		}
		_update_material();
	}
	const Transform3D xf = is_inside_tree() ? get_global_transform() : get_transform();
	const Vector3 l = xf.affine_inverse().xform(p_global);
	const Vector2i sz = Vector2i(splat_map->get_width(), splat_map->get_height());
	const bool two = splat_map_2.is_valid() && !splat_map_2->is_empty() && splat_map_2->get_width() == sz.x && splat_map_2->get_height() == sz.y;
	// The brush in the splat map's texels (stretched over the terrain).
	const Vector2 c((l.x / vertex_spacing + 0.5f) / map_w * sz.x - 0.5f, (l.z / vertex_spacing + 0.5f) / map_h * sz.y - 0.5f);
	const float rr = MAX(0.5f, p_radius / vertex_spacing / map_w * sz.x);
	const Point2i a(int(Math::floor(c.x - rr)), int(Math::floor(c.y - rr)));
	const Point2i b(int(Math::ceil(c.x + rr)), int(Math::ceil(c.y + rr)));
	const Rect2i r = Rect2i(a, b - a + Point2i(1, 1)).intersection(Rect2i(Point2i(), sz));
	if (r.size.x <= 0 || r.size.y <= 0 || (p_layer >= 5 && !two)) {
		return;
	}
	uint8_t *s0 = splat_map->ptrw();
	uint8_t *s1 = two ? splat_map_2->ptrw() : nullptr;
	const float strength = CLAMP(p_strength, 0.0f, 1.0f);
	for (int z = r.position.y; z < r.position.y + r.size.y; z++) {
		for (int x = r.position.x; x < r.position.x + r.size.x; x++) {
			const float t = strength * _brush_falloff(Vector2(x, z).distance_to(c) / rr);
			if (t <= 0.0f) {
				continue;
			}
			// Every layer's weight moves towards 0, the painted one's towards 1: the sum stays 1 (layer 0 the rest).
			uint8_t *p0 = s0 + (z * sz.x + x) * 4;
			uint8_t *p1 = s1 ? s1 + (z * sz.x + x) * 4 : nullptr;
			for (int ch = 0; ch < 8; ch++) {
				uint8_t *p = ch < 4 ? p0 + ch : (p1 ? p1 + (ch - 4) : nullptr);
				if (!p) {
					continue;
				}
				const float w = *p / 255.0f;
				const float target = (ch + 1 == p_layer) ? 1.0f : 0.0f;
				*p = uint8_t(CLAMP(Math::round(Math::lerp(w, target, t) * 255.0f), 0.0f, 255.0f));
			}
		}
	}
	_update_splat_region(0, r);
	if (two) {
		_update_splat_region(1, r);
	}
}

void FellowTerrain3D::_make_heightmap_editable() {
	if (heightmap.is_valid() && (heightmap->get_format() != Image::FORMAT_RF || heightmap->has_mipmaps())) {
		// In metres from now on: the heights as drawn.
		Vector<uint8_t> bytes;
		bytes.resize(sizeof(float) * heights.size());
		memcpy(bytes.ptrw(), heights.ptr(), bytes.size());
		heightmap = Image::create_from_data(map_w, map_h, false, Image::FORMAT_RF, bytes);
	}
}

void FellowTerrain3D::blit_heightmap_region(const Ref<Image> &p_region, const Vector2i &p_position) {
	ERR_FAIL_COND(p_region.is_null() || p_region->is_empty());
	_ensure_data();
	ERR_FAIL_COND_MSG(map_w < 2 || heightmap.is_null(), "The terrain has no heightmap to write into.");
	_make_heightmap_editable();
	Ref<Image> src = p_region;
	if (src->get_format() != Image::FORMAT_RF || src->has_mipmaps()) {
		src = heightmap_from_image(p_region, 0.0f, 1.0f);
	}
	const Rect2i r = Rect2i(p_position, src->get_size()).intersection(Rect2i(0, 0, map_w, map_h));
	if (r.size.x <= 0 || r.size.y <= 0) {
		return;
	}
	const float *sp = reinterpret_cast<const float *>(src->ptr());
	float *hp = reinterpret_cast<float *>(heightmap->ptrw());
	for (int z = r.position.y; z < r.position.y + r.size.y; z++) {
		memcpy(hp + z * map_w + r.position.x, sp + (z - p_position.y) * src->get_width() + (r.position.x - p_position.x), sizeof(float) * r.size.x);
	}
	_update_heights_region(r);
}

void FellowTerrain3D::blit_splat_region(int p_map, const Ref<Image> &p_region, const Vector2i &p_position) {
	ERR_FAIL_INDEX(p_map, 2);
	ERR_FAIL_COND(p_region.is_null() || p_region->is_empty());
	_ensure_data();
	Ref<Image> &img = p_map == 0 ? splat_map : splat_map_2;
	ERR_FAIL_COND_MSG(img.is_null() || img->is_empty() || img->get_format() != Image::FORMAT_RGBA8 || img->has_mipmaps(), "The splat map to write into is not an RGBA8 image without mipmaps (paint() makes it one).");
	Ref<Image> src = p_region;
	if (src->get_format() != Image::FORMAT_RGBA8 || src->has_mipmaps()) {
		src = p_region->duplicate();
		if (src->is_compressed()) {
			src->decompress();
		}
		src->clear_mipmaps();
		src->convert(Image::FORMAT_RGBA8);
	}
	const Rect2i r = Rect2i(p_position, src->get_size()).intersection(Rect2i(Point2i(), img->get_size()));
	if (r.size.x <= 0 || r.size.y <= 0) {
		return;
	}
	const uint8_t *sp = src->ptr();
	uint8_t *dp = img->ptrw();
	for (int z = r.position.y; z < r.position.y + r.size.y; z++) {
		memcpy(dp + (z * img->get_width() + r.position.x) * 4, sp + ((z - p_position.y) * src->get_width() + (r.position.x - p_position.x)) * 4, r.size.x * 4);
	}
	_update_splat_region(p_map, r);
}

// ---------------------------------------------------------------------------------------------------------------------
// Holes (decision 0172): a hole map marks vertices; a triangle with a marked vertex is neither drawn (the patches over
// holes draw with a material that discards it) nor collides (its heights NaN), and nothing is scattered on it.

void FellowTerrain3D::_build_holes() {
	holes.clear();
	hole_count = 0;
	hole_image.unref();
	hole_texture.unref();
	if (hole_map.is_valid() && !hole_map->is_empty() && map_w >= 2 && map_h >= 2) {
		Ref<Image> c = hole_map;
		if (c->get_format() != Image::FORMAT_L8 || c->has_mipmaps() || c->get_size() != Vector2i(map_w, map_h)) {
			c = hole_map->duplicate();
			if (c->is_compressed()) {
				c->decompress();
			}
			c->clear_mipmaps();
			c->convert(Image::FORMAT_L8);
			if (c->get_size() != Vector2i(map_w, map_h)) {
				c->resize(map_w, map_h, Image::INTERPOLATE_NEAREST);
			}
		}
		holes.resize(map_w * map_h);
		Vector<uint8_t> bytes;
		bytes.resize(map_w * map_h);
		uint8_t *dw = bytes.ptrw();
		const uint8_t *src = c->ptr();
		for (int i = 0; i < map_w * map_h; i++) {
			holes[i] = src[i] > 127 ? 1 : 0;
			dw[i] = holes[i] ? 255 : 0;
			hole_count += holes[i];
		}
		hole_image = Image::create_from_data(map_w, map_h, false, Image::FORMAT_R8, bytes);
		hole_texture = ImageTexture::create_from_image(hole_image);
	}
	_build_hole_blocks();
}

void FellowTerrain3D::_build_hole_blocks() {
	hole_blocks.clear();
	if (holes.is_empty() || minmax_size.is_empty()) {
		return;
	}
	hole_blocks.resize(minmax_size.size());
	for (uint32_t k = 0; k < minmax_size.size(); k++) {
		hole_blocks[k].resize(minmax_size[k].x * minmax_size[k].y);
		memset(hole_blocks[k].ptr(), 0, hole_blocks[k].size());
	}
	_update_hole_blocks(Rect2i(0, 0, map_w, map_h));
}

void FellowTerrain3D::_update_hole_blocks(const Rect2i &p_rect) {
	if (hole_blocks.is_empty() || holes.is_empty()) {
		return;
	}
	// Level 0: the blocks whose vertices (their edges' too: their triangles touch them) are in the region.
	const Rect2i r = p_rect.intersection(Rect2i(0, 0, map_w, map_h));
	if (r.size.x <= 0 || r.size.y <= 0) {
		return;
	}
	const int p = patch_size;
	const Vector2i s0 = minmax_size[0];
	Vector2i b0(MAX(0, (r.position.x - 1) / p), MAX(0, (r.position.y - 1) / p));
	Vector2i b1(MIN(s0.x - 1, (r.position.x + r.size.x) / p), MIN(s0.y - 1, (r.position.y + r.size.y) / p));
	for (int bz = b0.y; bz <= b1.y; bz++) {
		for (int bx = b0.x; bx <= b1.x; bx++) {
			uint8_t any = 0;
			const int x1 = MIN(map_w - 1, (bx + 1) * p);
			const int z1 = MIN(map_h - 1, (bz + 1) * p);
			for (int z = bz * p; z <= z1 && !any; z++) {
				const uint8_t *row = holes.ptr() + z * map_w;
				for (int x = bx * p; x <= x1; x++) {
					if (row[x]) {
						any = 1;
						break;
					}
				}
			}
			hole_blocks[0][bz * s0.x + bx] = any;
		}
	}
	for (uint32_t k = 1; k < hole_blocks.size(); k++) {
		b0 = Vector2i(b0.x / 2, b0.y / 2);
		b1 = Vector2i(b1.x / 2, b1.y / 2);
		const Vector2i ps = minmax_size[k - 1];
		const Vector2i s = minmax_size[k];
		for (int z = b0.y; z <= MIN(b1.y, s.y - 1); z++) {
			for (int x = b0.x; x <= MIN(b1.x, s.x - 1); x++) {
				uint8_t any = 0;
				for (int d = 0; d < 4; d++) {
					const int sx = x * 2 + (d & 1);
					const int sz = z * 2 + (d >> 1);
					if (sx < ps.x && sz < ps.y) {
						any |= hole_blocks[k - 1][sz * ps.x + sx];
					}
				}
				hole_blocks[k][z * s.x + x] = any;
			}
		}
	}
}

bool FellowTerrain3D::_patch_has_holes(const Patch &p_patch) const {
	if (hole_count <= 0) {
		return false;
	}
	// A patch of level L is a block of level L (patch_size << L texels); beyond the blocks known, drawn with holes.
	if (p_patch.level < 0 || p_patch.level >= int(hole_blocks.size())) {
		return true;
	}
	const Vector2i s = minmax_size[p_patch.level];
	if (p_patch.x < 0 || p_patch.z < 0 || p_patch.x >= s.x || p_patch.z >= s.y) {
		return true;
	}
	return hole_blocks[p_patch.level][p_patch.z * s.x + p_patch.x] != 0;
}

bool FellowTerrain3D::_is_hole_triangle(float p_fx, float p_fz) const {
	if (hole_count <= 0 || holes.is_empty()) {
		return false;
	}
	const int x = CLAMP(int(p_fx), 0, map_w - 2);
	const int z = CLAMP(int(p_fz), 0, map_h - 2);
	const uint8_t *h = holes.ptr();
	// The two triangles of a cell share the diagonal from (x + 1, z) to (x, z + 1).
	if (h[z * map_w + x + 1] || h[(z + 1) * map_w + x]) {
		return true;
	}
	return (p_fx - x) + (p_fz - z) <= 1.0f ? h[z * map_w + x] != 0 : h[(z + 1) * map_w + x + 1] != 0;
}

bool FellowTerrain3D::_make_hole_map_editable() {
	// An L8 image at the heights' size, without mipmaps (made, or converted): true when it was replaced.
	if (hole_map.is_null() || hole_map->is_empty()) {
		hole_map = Image::create_empty(map_w, map_h, false, Image::FORMAT_L8);
		hole_map->fill(Color(0, 0, 0));
		return true;
	}
	if (hole_map->get_format() != Image::FORMAT_L8 || hole_map->has_mipmaps() || hole_map->get_size() != Vector2i(map_w, map_h)) {
		Ref<Image> c = hole_map->duplicate();
		if (c->is_compressed()) {
			c->decompress();
		}
		c->clear_mipmaps();
		c->convert(Image::FORMAT_L8);
		if (c->get_size() != Vector2i(map_w, map_h)) {
			c->resize(map_w, map_h, Image::INTERPOLATE_NEAREST);
		}
		hole_map = c;
		return true;
	}
	return false;
}

void FellowTerrain3D::_update_holes_region(const Rect2i &p_rect) {
	const Rect2i r = p_rect.intersection(Rect2i(0, 0, map_w, map_h));
	if (r.size.x <= 0 || r.size.y <= 0 || hole_map.is_null() || holes.is_empty() || hole_image.is_null()) {
		return;
	}
	const uint8_t *src = hole_map->ptr();
	uint8_t *img = hole_image->ptrw();
	for (int z = r.position.y; z < r.position.y + r.size.y; z++) {
		for (int x = r.position.x; x < r.position.x + r.size.x; x++) {
			const int i = z * map_w + x;
			const uint8_t v = src[i] > 127 ? 1 : 0;
			hole_count += int(v) - int(holes[i]);
			holes[i] = v;
			img[i] = v ? 255 : 0;
		}
	}
	_update_hole_blocks(r);
	edit_holes = edit_holes.size.x > 0 ? edit_holes.merge(r) : r;
	_holes_changed(r, false);
}

void FellowTerrain3D::_holes_changed(const Rect2i &p_rect, bool p_rebuilt) {
	if (p_rebuilt && is_inside_tree()) {
		// The first hole map (or one converted): its texture, material and the patches' MultiMeshes made.
		_create_hole_instances();
		material_dirty = true;
		edit_holes = Rect2i(); // the texture is new
	}
	// The triangles around the region's vertices: their foliage scattered again, their collision made again.
	const Rect2i g = p_rect.grow(1).intersection(Rect2i(0, 0, map_w, map_h));
	_drop_foliage_in(Rect2(Vector2(g.position) * vertex_spacing, Vector2(g.size) * vertex_spacing));
	edit_heights = edit_heights.size.x > 0 ? edit_heights.merge(g) : g;
	if (set.shown >= 0) {
		set.patches[set.shown].clear(); // split again
	}
	set.selection_valid = false;
	_queue_edit_flush();
}

void FellowTerrain3D::paint_holes(const Vector3 &p_global, float p_radius, bool p_hole) {
	_paint_holes_local(p_global, p_radius, p_hole);
	if (region_registered && !region_forwarding) {
		_region_each_touched(p_global, p_radius, [&](FellowTerrain3D *p_t) { p_t->_paint_holes_local(p_global, p_radius, p_hole); });
	}
}

void FellowTerrain3D::_paint_holes_local(const Vector3 &p_global, float p_radius, bool p_hole) {
	_ensure_data();
	if (map_w < 2) {
		return;
	}
	const bool rebuilt = _make_hole_map_editable();
	Vector2 c;
	float rr = 0.0f;
	const Rect2i r = _brush_texels(p_global, p_radius, c, rr);
	if (r.size.x <= 0 || r.size.y <= 0) {
		if (rebuilt) {
			_build_holes();
			_holes_changed(Rect2i(), true);
		}
		return;
	}
	uint8_t *w = hole_map->ptrw();
	const uint8_t v = p_hole ? 255 : 0;
	for (int z = r.position.y; z < r.position.y + r.size.y; z++) {
		for (int x = r.position.x; x < r.position.x + r.size.x; x++) {
			if (Vector2(x, z).distance_to(c) <= rr) {
				w[z * map_w + x] = v;
			}
		}
	}
	if (rebuilt || holes.is_empty()) {
		_build_holes();
		_holes_changed(r, true);
	} else {
		_update_holes_region(r);
	}
}

void FellowTerrain3D::blit_hole_region(const Ref<Image> &p_region, const Vector2i &p_position) {
	ERR_FAIL_COND(p_region.is_null() || p_region->is_empty());
	_ensure_data();
	ERR_FAIL_COND_MSG(map_w < 2, "The terrain has no heightmap for holes.");
	const bool rebuilt = _make_hole_map_editable();
	Ref<Image> src = p_region;
	if (src->get_format() != Image::FORMAT_L8 || src->has_mipmaps()) {
		src = p_region->duplicate();
		if (src->is_compressed()) {
			src->decompress();
		}
		src->clear_mipmaps();
		src->convert(Image::FORMAT_L8);
	}
	const Rect2i r = Rect2i(p_position, src->get_size()).intersection(Rect2i(0, 0, map_w, map_h));
	if (r.size.x > 0 && r.size.y > 0) {
		const uint8_t *sp = src->ptr();
		uint8_t *dp = hole_map->ptrw();
		for (int z = r.position.y; z < r.position.y + r.size.y; z++) {
			memcpy(dp + z * map_w + r.position.x, sp + (z - p_position.y) * src->get_width() + (r.position.x - p_position.x), r.size.x);
		}
	}
	if (rebuilt || holes.is_empty()) {
		_build_holes();
		_holes_changed(r, true);
	} else {
		_update_holes_region(r);
	}
}

bool FellowTerrain3D::is_hole(const Vector3 &p_global) const {
	_ensure_data();
	const Transform3D xf = is_inside_tree() ? get_global_transform() : get_transform();
	const Vector3 l = xf.affine_inverse().xform(p_global);
	const float fx = l.x / vertex_spacing;
	const float fz = l.z / vertex_spacing;
	if (map_w < 2 || fx < 0.0f || fz < 0.0f || fx > float(map_w - 1) || fz > float(map_h - 1)) {
		return false;
	}
	return _is_hole_triangle(fx, fz);
}

// ---------------------------------------------------------------------------------------------------------------------
// Queries

float FellowTerrain3D::_height_local(float p_x, float p_z) const {
	const float fx = p_x / vertex_spacing;
	const float fz = p_z / vertex_spacing;
	if (map_w < 2 || fx < 0.0f || fz < 0.0f || fx > float(map_w - 1) || fz > float(map_h - 1)) {
		return Math::NaN;
	}
	if (hole_count > 0 && _is_hole_triangle(fx, fz)) {
		return Math::NaN; // decision 0172: no ground in a hole
	}
	const int x = MIN(int(fx), map_w - 2);
	const int z = MIN(int(fz), map_h - 2);
	const float tx = fx - x;
	const float tz = fz - z;
	const float *h = heights.ptr();
	const float a = h[z * map_w + x];
	const float b = h[z * map_w + x + 1];
	const float c = h[(z + 1) * map_w + x];
	const float d = h[(z + 1) * map_w + x + 1];
	// The mesh's triangles (diagonal from (x + 1, z) to (x, z + 1)), as the GPU draws the finest level.
	if (tx + tz <= 1.0f) {
		return a + (b - a) * tx + (c - a) * tz;
	}
	return d + (c - d) * (1.0f - tx) + (b - d) * (1.0f - tz);
}

void FellowTerrain3D::_ensure_data() const {
	if (data_dirty) {
		const_cast<FellowTerrain3D *>(this)->_rebuild_data();
	}
}

float FellowTerrain3D::get_height(const Vector3 &p_global) const {
	_ensure_data();
	const Transform3D xf = is_inside_tree() ? get_global_transform() : get_transform();
	const Vector3 l = xf.affine_inverse().xform(p_global);
	const float h = _height_local(l.x, l.z);
	if (Math::is_nan(h)) {
		return h;
	}
	return xf.xform(Vector3(l.x, h, l.z)).y;
}

Vector3 FellowTerrain3D::get_normal(const Vector3 &p_global) const {
	_ensure_data();
	const Transform3D xf = is_inside_tree() ? get_global_transform() : get_transform();
	const Vector3 l = xf.affine_inverse().xform(p_global);
	const float e = vertex_spacing;
	const float hl = _height_local(MAX(0.0f, l.x - e), l.z);
	const float hr = _height_local(MIN(float(map_w - 1) * e, l.x + e), l.z);
	const float hd = _height_local(l.x, MAX(0.0f, l.z - e));
	const float hu = _height_local(l.x, MIN(float(map_h - 1) * e, l.z + e));
	if (Math::is_nan(hl) || Math::is_nan(hr) || Math::is_nan(hd) || Math::is_nan(hu)) {
		return Vector3();
	}
	const Vector3 n((hl - hr) / (2.0f * e), 1.0f, (hd - hu) / (2.0f * e));
	return xf.basis.orthonormalized().xform(n.normalized()).normalized();
}

PackedFloat32Array FellowTerrain3D::get_layer_weights(const Vector3 &p_global) const {
	_ensure_data();
	PackedFloat32Array r;
	r.resize(MAX_LAYERS);
	r.fill(0.0f);
	const Transform3D xf = is_inside_tree() ? get_global_transform() : get_transform();
	const Vector3 l = xf.affine_inverse().xform(p_global);
	if (map_w < 2) {
		return r;
	}
	const float u = CLAMP((l.x / vertex_spacing + 0.5f) / map_w, 0.0f, 1.0f);
	const float v = CLAMP((l.z / vertex_spacing + 0.5f) / map_h, 0.0f, 1.0f);
	float sum = 0.0f;
	for (int s = 0; s < 2; s++) {
		const Ref<Image> img = s == 0 ? splat_map : splat_map_2;
		if (img.is_null() || img->is_empty() || img->is_compressed()) {
			continue;
		}
		const int px = CLAMP(int(u * img->get_width()), 0, img->get_width() - 1);
		const int pz = CLAMP(int(v * img->get_height()), 0, img->get_height() - 1);
		const Color c = img->get_pixel(px, pz);
		const float w[4] = { c.r, c.g, c.b, c.a };
		for (int i = 0; i < 4; i++) {
			r.write[1 + s * 4 + i] = w[i];
			sum += w[i];
		}
	}
	r.write[0] = MAX(0.0f, 1.0f - sum);
	return r;
}

AABB FellowTerrain3D::get_aabb() const {
	_ensure_data();
	if (map_w < 2) {
		return AABB();
	}
	return AABB(Vector3(0, height_min, 0), Vector3(float(map_w - 1) * vertex_spacing, height_max - height_min, float(map_h - 1) * vertex_spacing));
}

Dictionary FellowTerrain3D::get_stats() const {
	Dictionary d;
	const int n = set.shown >= 0 ? int(set.patches[set.shown].size()) : 0;
	d["patches"] = n;
	d["triangles"] = n * patch_size * patch_size * 2;
	d["levels"] = top_level + 1;
	d["lod_distance"] = ranges[0];
	d["selections"] = int64_t(selections);
	d["swaps"] = int64_t(swaps);
	d["last_select_usec"] = int64_t(last_select_usec);
	d["process_usec_mean"] = process_frames > 0 ? double(process_usec_total) / double(process_frames) : 0.0;
	d["process_usec_max"] = int64_t(process_usec_max);
	d["process_usec_last"] = int64_t(process_usec_last);
	d["collision_shapes"] = int(shapes.size());
	d["edit_flush_usec"] = int64_t(edit_flush_usec);
	d["enter_usec"] = int64_t(enter_usec);
	d["foliage_cells"] = int(foliage_cells.size());
	d["foliage_instances"] = foliage_instances;
	d["foliage_impostor_instances"] = foliage_impostor_instances;
	d["hole_vertices"] = hole_count;
	d["hole_patches"] = set.shown >= 0 ? set.hole_patches[set.shown] : 0;
	d["map_size"] = Vector2i(map_w, map_h);
	d["virtual_texture_pages"] = vt ? vt->get_resident_count() : 0; // milestone 70
	d["virtual_texture_missing"] = vt ? vt->get_missing_count() : 0;
	PackedInt32Array per_level;
	per_level.resize(top_level + 1);
	per_level.fill(0);
	if (set.shown >= 0) {
		for (const Patch &p : set.patches[set.shown]) {
			per_level.write[p.level]++;
		}
	}
	d["patches_per_level"] = per_level;
	return d;
}

Array FellowTerrain3D::make_proxy_arrays(int p_quads) {
	_ensure_data();
	Array arrays;
	if (map_w < 2 || map_h < 2) {
		return arrays;
	}
	const int step = MAX(1, (MAX(map_w, map_h) - 1) / MAX(1, p_quads));
	LocalVector<int> xs;
	LocalVector<int> zs;
	for (int x = 0; x < map_w - 1; x += step) {
		xs.push_back(x);
	}
	xs.push_back(map_w - 1);
	for (int z = 0; z < map_h - 1; z += step) {
		zs.push_back(z);
	}
	zs.push_back(map_h - 1);
	// The layers' mean colours, linear: the colour times the albedo texture's mean (as the shader multiplies them).
	Color layer_mean[MAX_LAYERS];
	for (int i = 0; i < MAX_LAYERS; i++) {
		Ref<FellowTerrainLayer> l = i < layers.size() ? Ref<FellowTerrainLayer>(layers[i]) : Ref<FellowTerrainLayer>();
		layer_mean[i] = l.is_valid() ? l->get_albedo_color().srgb_to_linear() * FellowCellProxies::texture_average(l->get_albedo_texture()) : Color(1, 1, 1);
	}
	PackedVector3Array verts;
	PackedVector3Array normals;
	PackedColorArray colors;
	const int nx = xs.size();
	const int nz = zs.size();
	const float inv = 1.0f / (2.0f * vertex_spacing);
	for (int j = 0; j < nz; j++) {
		for (int i = 0; i < nx; i++) {
			const int x = xs[i];
			const int z = zs[j];
			verts.push_back(Vector3(x * vertex_spacing, heights[z * map_w + x], z * vertex_spacing));
			const float hl = heights[z * map_w + MAX(0, x - 1)];
			const float hr = heights[z * map_w + MIN(map_w - 1, x + 1)];
			const float hd = heights[MAX(0, z - 1) * map_w + x];
			const float hu = heights[MIN(map_h - 1, z + 1) * map_w + x];
			normals.push_back(Vector3((hl - hr) * inv, 1.0f, (hd - hu) * inv).normalized());
			Color c(0, 0, 0);
			for (int l = 0; l < MAX_LAYERS; l++) {
				const float w = _layer_weight_local(l, x * vertex_spacing, z * vertex_spacing);
				if (w > 0.0f) {
					c += layer_mean[l] * w;
				}
			}
			c.a = 1.0f;
			colors.push_back(c);
		}
	}
	PackedInt32Array indices;
	auto hole = [&](int p_i, int p_j) { return !holes.is_empty() && holes[zs[p_j] * map_w + xs[p_i]] != 0; };
	for (int j = 0; j + 1 < nz; j++) {
		for (int i = 0; i + 1 < nx; i++) {
			const int a = j * nx + i;
			const int b = a + 1;
			const int c = a + nx;
			const int d = c + 1;
			// The mesh's diagonal (b to c); a triangle with a hole's vertex left out.
			if (!(hole(i, j) || hole(i + 1, j) || hole(i, j + 1))) {
				indices.push_back(a);
				indices.push_back(b);
				indices.push_back(c);
			}
			if (!(hole(i + 1, j) || hole(i + 1, j + 1) || hole(i, j + 1))) {
				indices.push_back(b);
				indices.push_back(d);
				indices.push_back(c);
			}
		}
	}
	arrays.resize(Mesh::ARRAY_MAX);
	arrays[Mesh::ARRAY_VERTEX] = verts;
	arrays[Mesh::ARRAY_NORMAL] = normals;
	arrays[Mesh::ARRAY_COLOR] = colors;
	arrays[Mesh::ARRAY_INDEX] = indices;
	return arrays;
}

void FellowTerrain3D::prepare_data() {
	if (data_dirty && !is_inside_tree()) {
		_rebuild_data();
	}
}

void FellowTerrain3D::update_heightmap() {
	data_dirty = true;
	if (is_inside_tree()) {
		_rebuild_data();
		_update_material();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Foliage impostors baked into resources (decision 0172): each kind with an impostor distance rendered from N x N
// directions (FellowImpostorBaker, in this terrain's world, one view a frame), saved as a quad mesh with its material
// and atlases (lossless) under p_directory, and set as the kind's impostor.

int FellowTerrain3D::bake_foliage_impostors(const String &p_directory, int p_frames, int p_resolution) {
	ERR_FAIL_COND_V_MSG(!is_inside_tree(), 0, "The terrain must be in the scene tree to bake its foliage's impostors (they are rendered in viewports).");
	ERR_FAIL_COND_V_MSG(impostor_bakes_pending > 0, 0, "The foliage's impostors are being baked already.");
	ERR_FAIL_COND_V_MSG(RenderingServer::get_singleton()->get_rendering_device() == nullptr, 0, "Baking impostors needs the Forward+ or Mobile renderer.");
	ERR_FAIL_COND_V(p_directory.is_empty(), 0);
	{
		Ref<DirAccess> da = DirAccess::create_for_path(p_directory);
		if (da.is_valid() && !da->dir_exists(p_directory)) {
			da->make_dir_recursive(p_directory);
		}
	}
	if (!impostor_baker) {
		impostor_baker = memnew(FellowImpostorBaker);
		impostor_baker->set_name("ImpostorBaker");
		add_child(impostor_baker, false, INTERNAL_MODE_BACK);
	}
	impostor_bake_paths.clear();
	int queued = 0;
	for (int i = 0; i < foliage.size(); i++) {
		Ref<FellowTerrainFoliage> f = foliage[i];
		if (f.is_null() || f->get_mesh().is_null() || f->get_impostor_distance() <= 0.0f) {
			continue;
		}
		String base = f->get_mesh()->get_path().get_file().get_basename();
		if (base.contains("::") || base.is_empty()) {
			base = f->get_mesh()->get_name();
		}
		const String name = vformat("%s_foliage_%d%s_impostor.res", String(get_name()).validate_filename(), i, base.is_empty() ? String() : "_" + base.validate_filename());
		queued++;
		impostor_bakes_pending++;
		impostor_baker->queue_bake(f->get_mesh(), Ref<Material>(), p_frames, p_resolution, callable_mp(this, &FellowTerrain3D::_foliage_impostor_baked).bind(i, p_directory.path_join(name)), true);
	}
	if (queued == 0) {
		WARN_PRINT("FellowTerrain3D: no foliage kind has a mesh and an impostor distance; nothing to bake.");
	}
	return queued;
}

void FellowTerrain3D::_foliage_impostor_baked(const Ref<ArrayMesh> &p_quad, int p_kind, const String &p_path) {
	impostor_bakes_pending = MAX(0, impostor_bakes_pending - 1);
	if (p_quad.is_valid()) {
		const Error err = ResourceSaver::save(p_quad, p_path);
		if (err == OK) {
			// The foliage refers to the file when the scene is saved, not to a copy (FLAG_CHANGE_PATH keeps no path).
			p_quad->set_path(p_path, true);
			impostor_bake_paths.push_back(p_path);
			if (p_kind < foliage.size()) {
				Ref<FellowTerrainFoliage> f = foliage[p_kind];
				if (f.is_valid()) {
					f->set_impostor(p_quad);
				}
			}
		} else {
			ERR_PRINT(vformat("FellowTerrain3D: could not save the impostor \"%s\" (error %d).", p_path, int(err)));
		}
	}
	if (impostor_bakes_pending == 0) {
		emit_signal(SNAME("foliage_impostors_baked"), impostor_bake_paths);
		update_configuration_warnings();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Properties

void FellowTerrain3D::set_heightmap(const Ref<Image> &p_image) {
	heightmap = p_image;
	update_heightmap();
	update_configuration_warnings();
}

void FellowTerrain3D::set_splat_map(const Ref<Image> &p_image) {
	splat_map = p_image;
	update_heightmap();
}

void FellowTerrain3D::set_splat_map_2(const Ref<Image> &p_image) {
	splat_map_2 = p_image;
	update_heightmap();
}

void FellowTerrain3D::set_hole_map(const Ref<Image> &p_image) {
	hole_map = p_image;
	update_heightmap();
	update_configuration_warnings();
}

void FellowTerrain3D::set_layers(const TypedArray<FellowTerrainLayer> &p_layers) {
	const Callable cb = callable_mp(this, &FellowTerrain3D::_layer_changed);
	for (int i = 0; i < layers.size(); i++) {
		Ref<FellowTerrainLayer> l = layers[i];
		if (l.is_valid() && l->is_connected(CoreStringName(changed), cb)) {
			l->disconnect(CoreStringName(changed), cb);
		}
	}
	layers = p_layers;
	if (layers.size() > MAX_LAYERS) {
		WARN_PRINT(vformat("FellowTerrain3D: %d layers, the first %d are used.", layers.size(), MAX_LAYERS));
	}
	for (int i = 0; i < layers.size(); i++) {
		Ref<FellowTerrainLayer> l = layers[i];
		if (l.is_valid() && !l->is_connected(CoreStringName(changed), cb)) {
			l->connect(CoreStringName(changed), cb);
		}
	}
	_layer_changed();
}

void FellowTerrain3D::set_vertex_spacing(float p_spacing) {
	vertex_spacing = MAX(0.01f, p_spacing);
	update_heightmap();
}

void FellowTerrain3D::set_patch_size(int p_size) {
	int s = 8;
	while (s < p_size && s < 64) {
		s *= 2;
	}
	patch_size = s;
	update_heightmap();
}

void FellowTerrain3D::set_lod_distance(float p_distance) {
	lod_distance = MAX(0.0f, p_distance);
	material_dirty = true;
	set.selection_valid = false;
}

void FellowTerrain3D::set_morph_ratio(float p_ratio) {
	morph_ratio = CLAMP(p_ratio, 0.05f, 0.95f);
	material_dirty = true;
	set.selection_valid = false;
}

void FellowTerrain3D::set_height_blend(float p_blend) {
	height_blend = MAX(0.0f, p_blend);
	_set_material_parameter("height_blend", height_blend);
	if (vt) {
		vt->invalidate_all();
	}
}

void FellowTerrain3D::set_macro_variation(float p_variation) {
	macro_variation = CLAMP(p_variation, 0.0f, 1.0f);
	_set_material_parameter("macro_variation", macro_variation);
	if (vt) {
		vt->invalidate_all();
	}
}

void FellowTerrain3D::set_debug_view(DebugView p_view) {
	debug_view = p_view;
	_set_material_parameter("debug_view", int(debug_view));
}

void FellowTerrain3D::set_cast_shadows(bool p_enable) {
	cast_shadows = p_enable;
	_update_instance_settings();
}

void FellowTerrain3D::set_render_layer_mask(uint32_t p_mask) {
	render_layer_mask = p_mask;
	_update_instance_settings();
}

void FellowTerrain3D::set_collision_enabled(bool p_enable) {
	collision_enabled = p_enable;
	if (is_inside_tree()) {
		_update_collision();
	}
}

void FellowTerrain3D::set_collision_layer(uint32_t p_layer) {
	collision_layer = p_layer;
	if (body.is_valid()) {
		PhysicsServer3D::get_singleton()->body_set_collision_layer(body, collision_layer);
	}
}

void FellowTerrain3D::set_collision_mask(uint32_t p_mask) {
	collision_mask = p_mask;
	if (body.is_valid()) {
		PhysicsServer3D::get_singleton()->body_set_collision_mask(body, collision_mask);
	}
}

void FellowTerrain3D::set_collision_region_size(int p_size) {
	collision_region_size = CLAMP(p_size, 16, 4096);
	if (is_inside_tree()) {
		_update_collision();
	}
}

PackedStringArray FellowTerrain3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	if (heightmap.is_null() || heightmap->is_empty()) {
		warnings.push_back(RTR("A heightmap (an Image of heights in metres, FORMAT_RF) is required for the terrain to be drawn. FellowTerrain3D.heightmap_from_image() converts a grey image."));
	} else if (heightmap->get_width() < 2 || heightmap->get_height() < 2) {
		warnings.push_back(RTR("The heightmap needs at least 2 x 2 texels."));
	}
	if (layers.size() > MAX_LAYERS) {
		warnings.push_back(vformat(RTR("Only the first %d layers are used."), MAX_LAYERS));
	}
	if (FellowWarnings::compatibility()) {
		// Milestone 392: a web browser's or a phone's 16 texture units hold the maps and about 8 layer textures beside
		// stock's lighting (the sky, the shadows, a reflection probe) and the rain's shelter.
		int samplers = 4 + (holes.is_empty() ? 0 : 1);
		for (uint32_t m = _sampled_layer_textures(); m; m &= m - 1) {
			samplers++;
		}
		if (samplers > 12) {
			warnings.push_back(vformat(RTR("The layers' textures and the terrain's maps make %d textures to read. With the Compatibility renderer a web browser or a phone has room for 12 beside the lighting's (16 texture units in all): fewer layers with textures, or without normal maps, keep the terrain drawn there."), samplers));
		}
	}
	if (_vt_wanted() && RenderingServer::get_singleton()->get_rendering_device() == nullptr) {
		warnings.push_back(RTR("The virtual texture needs a rendering device (the Forward+ or Mobile renderer): the layers are drawn as without it."));
	}
	if (hole_map.is_valid() && !hole_map->is_empty() && heightmap.is_valid() && !heightmap->is_empty() && hole_map->get_size() != heightmap->get_size()) {
		warnings.push_back(RTR("The hole map is not the heightmap's size: it is stretched over it (nearest texel)."));
	}
	for (int i = 0; i < foliage.size(); i++) {
		Ref<FellowTerrainFoliage> f = foliage[i];
		if (f.is_valid() && f->get_strand_range() > 0.0f && !Fellow::instance_ranges()) {
			// Milestone 385 (decision 0542): the blades hide the meshes within their range by the instances' ranges
			// (milestone 429, decision 0587: Compatibility draws the blades too).
			warnings.push_back(vformat(RTR("Foliage kind %d's grass blades need the instances' ranges: FellowEngine's geometry on, and on the Forward+ renderer rendering/fellow/geometry/multimesh_culling. Its meshes are drawn instead."), i));
		}
		if (f.is_null() || f->get_impostor_distance() <= 0.0f) {
			continue;
		}
		if (f->get_impostor().is_null()) {
			warnings.push_back(vformat(RTR("Foliage kind %d has an impostor distance but no impostor: bake them (the terrain's Bake Impostors button, or bake_foliage_impostors()). Until then its meshes are drawn up to its range."), i));
		} else if (f->get_impostor_distance() >= f->get_range()) {
			warnings.push_back(vformat(RTR("Foliage kind %d's impostor distance is beyond its range: the impostor is never drawn."), i));
		} else if (!Fellow::instance_ranges()) {
			warnings.push_back(vformat(RTR("Foliage kind %d's impostor needs the instances' ranges: rendering/fellow/geometry/multimesh_culling on the Forward+ renderer (and FellowEngine's geometry on); without them the meshes are drawn up to the range."), i));
		}
	}
	return warnings;
}

// ---------------------------------------------------------------------------------------------------------------------
// The virtual texture (milestone 70, decision 0178): FellowTerrainVT chooses the pages a view wants and bakes the missing
// ones from the terrain's maps and layers; the shader reads them through the page table.

void FellowTerrain3D::set_virtual_texture(bool p_enable) {
	virtual_texture = p_enable;
	_vt_setup();
	update_configuration_warnings();
}

void FellowTerrain3D::set_virtual_texture_texels_per_meter(float p_texels) {
	virtual_texture_texels_per_meter = CLAMP(p_texels, 1.0f, 512.0f);
	if (vt) {
		_vt_setup(); // a new page geometry
	}
}

void FellowTerrain3D::set_virtual_texture_lod_bias(float p_bias) {
	virtual_texture_lod_bias = CLAMP(p_bias, -2.0f, 4.0f);
	if (vt) {
		Vector4 vp = vt->get_shader_params();
		vp.w = virtual_texture_lod_bias;
		_set_material_parameter("vt_params", vp);
	}
}

bool FellowTerrain3D::_vt_wanted() const {
	return virtual_texture || bool(GLOBAL_GET_CACHED(bool, "rendering/fellow/terrain/virtual_texture_all"));
}

void FellowTerrain3D::_vt_setup(bool p_update_material) {
	const bool want = _vt_wanted() && is_inside_tree() && map_w >= 2 && map_h >= 2 && !data_dirty &&
			RenderingServer::get_singleton()->get_rendering_device() != nullptr;
	if (!want) {
		_vt_free();
		return;
	}
	const uint64_t t0 = OS::get_singleton()->get_ticks_usec();
	if (!vt) {
		vt = memnew(FellowTerrainVT);
	}
	vt->configure(Vector2(map_w - 1, map_h - 1) * vertex_spacing, virtual_texture_texels_per_meter);
	if (!vt->is_configured()) {
		_vt_free();
		return;
	}
	vt->update_heights(heights.ptr(), map_w, map_h, vertex_spacing);
	const Transform3D xf = get_global_transform();
	vt_world_offset = region_group.is_empty() ? Vector2() : Vector2(xf.origin.x, xf.origin.z);
	material_dirty = true;
	if (p_update_material) {
		_update_material();
	}
	Fellow::stats().terrain_vt_setup_usec.add(OS::get_singleton()->get_ticks_usec() - t0);
}

void FellowTerrain3D::_vt_free() {
	if (!vt) {
		return;
	}
	memdelete(vt);
	vt = nullptr;
	vt_jobs.clear();
	material_dirty = true;
	if (is_inside_tree() && material.is_valid()) {
		_update_material();
	}
}

void FellowTerrain3D::_vt_invalidate_texels(const Rect2i &p_texels, const Vector2i &p_map_size) {
	if (!vt || p_map_size.x < 1 || p_map_size.y < 1 || !p_texels.has_area()) {
		return;
	}
	// A map's texel (the heights', or a splat map's of another size) over the terrain: the shader's map_uv() scaled.
	const Vector2 metres_per_texel = Vector2(map_w, map_h) * vertex_spacing / Vector2(p_map_size);
	const Vector2 from = Vector2(p_texels.position) * metres_per_texel - Vector2(0.5f, 0.5f) * vertex_spacing;
	vt->invalidate(Rect2(from, Vector2(p_texels.size) * metres_per_texel).grow(MAX(metres_per_texel.x, metres_per_texel.y)));
}

void FellowTerrain3D::_vt_bake_params(FellowTerrainVT::BakeParams &r_params) const {
	r_params.heightmap = height_texture.is_valid() ? height_texture->get_rid() : RID();
	r_params.normalmap = normal_texture.is_valid() ? normal_texture->get_rid() : RID();
	r_params.splat[0] = splat_texture.is_valid() ? splat_texture->get_rid() : RID();
	r_params.splat[1] = splat_texture_2.is_valid() ? splat_texture_2->get_rid() : RID();
	PackedColorArray colors;
	PackedVector4Array params;
	PackedVector4Array flags;
	_layer_arrays(colors, params, flags);
	for (int i = 0; i < MAX_LAYERS && i < FellowTerrainVT::LAYERS; i++) {
		Ref<FellowTerrainLayer> l = i < layers.size() ? Ref<FellowTerrainLayer>(layers[i]) : Ref<FellowTerrainLayer>();
		r_params.albedo[i] = l.is_valid() && l->get_albedo_texture().is_valid() ? l->get_albedo_texture()->get_rid() : RID();
		r_params.normal[i] = l.is_valid() && l->get_normal_texture().is_valid() ? l->get_normal_texture()->get_rid() : RID();
		const Color &c = colors[i];
		r_params.layer_color[i] = Vector4(c.r, c.g, c.b, c.a);
		r_params.layer_params[i] = params[i];
		r_params.layer_flags[i] = flags[i];
	}
	r_params.map_texels = Vector2(MAX(1, map_w), MAX(1, map_h));
	r_params.world_offset = vt_world_offset;
	r_params.spacing = vertex_spacing;
	r_params.texels_per_metre = vt->get_texels_per_metre();
	r_params.height_blend = height_blend;
	r_params.macro_variation = macro_variation;
}

void FellowTerrain3D::_process_vt(Camera3D *p_camera) {
	if (!p_camera || !_vt_active()) {
		return;
	}
	const uint64_t t0 = OS::get_singleton()->get_ticks_usec();
	if (material_dirty) {
		_update_material();
	}
	// The camera's frustum and a pixel's angle, once a frame for every terrain (milestone 71).
	static uint64_t cam_frame = UINT64_MAX;
	static ObjectID cam_id;
	static Vector<Plane> cam_planes;
	static Vector3 cam_position;
	static float cam_pixel_angle = 0.001f;
	const uint64_t now = Engine::get_singleton()->get_process_frames();
	if (cam_frame != now || cam_id != p_camera->get_instance_id()) {
		cam_frame = now;
		cam_id = p_camera->get_instance_id();
		cam_planes = p_camera->get_frustum();
		cam_position = p_camera->get_global_position();
		// A pixel's angle in the 3D frame (its resolution with the viewport's 3D scaling).
		Viewport *vp = p_camera->get_viewport();
		Vector2 size = vp ? vp->get_visible_rect().size : Vector2(1920, 1080);
		if (vp) {
			size *= vp->get_scaling_3d_scale();
		}
		if (p_camera->get_projection() == Camera3D::PROJECTION_PERSPECTIVE) {
			const bool keep_width = p_camera->get_keep_aspect_mode() == Camera3D::KEEP_WIDTH;
			cam_pixel_angle = 2.0f * Math::tan(Math::deg_to_rad(p_camera->get_fov()) * 0.5f) / MAX(1.0f, keep_width ? size.x : size.y);
		} else {
			// Orthogonal: a pixel's width everywhere, as an angle seen from 1 m (the distances measured from the camera's
			// plane would be another model; a terrain is rarely seen so).
			cam_pixel_angle = p_camera->get_size() / MAX(1.0f, size.y);
		}
	}
	FellowTerrainVT::View view;
	const Transform3D inv = get_global_transform().affine_inverse();
	view.camera = inv.xform(cam_position);
	vt_jobs.clear();
	if (!vt->keep(view.camera, virtual_texture_lod_bias)) {
		for (const Plane &p : cam_planes) {
			view.frustum.push_back(inv.xform(p));
		}
		view.pixel_angle = cam_pixel_angle;
		vt->update(view, virtual_texture_lod_bias, vt_jobs);
	}
	if (!vt_jobs.is_empty() || vt->is_overview_due()) {
		FellowTerrainVT::BakeParams params;
		_vt_bake_params(params);
		vt->bake(vt_jobs, params);
	}
	vt->upload_page_table();
	Fellow::stats().terrain_vt_update_usec.add(OS::get_singleton()->get_ticks_usec() - t0);
}

Dictionary FellowTerrain3D::get_virtual_texture_stats() const {
	Dictionary d = FellowTerrainVT::get_cache_stats();
	d["active"] = _vt_active();
	if (vt) {
		d["texels_per_meter"] = vt->get_texels_per_metre();
		d["mips"] = vt->get_mip_count();
		d["pages0"] = vt->get_pages0();
		d["resident"] = vt->get_resident_count();
		d["wanted"] = vt->get_wanted_count();
		d["missing"] = vt->get_missing_count();
		d["baked_total"] = int64_t(vt->get_baked_count());
		d["overview_baked"] = int64_t(vt->get_overview_baked_count());
		d["updates"] = int64_t(vt->get_update_count());
		d["visits"] = int64_t(vt->get_visit_count()); // the updates that chose the pages again
	}
	return d;
}

void FellowTerrain3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_WORLD: {
			const uint64_t t0 = OS::get_singleton()->get_ticks_usec();
			if (data_dirty) {
				_rebuild_data();
			} else {
				_update_collision();
			}
			_vt_setup(false); // milestone 70 (the material updated next)
			const uint64_t t1 = OS::get_singleton()->get_ticks_usec();
			_update_material();
			_create_instances();
			const uint64_t t2 = OS::get_singleton()->get_ticks_usec();
			_region_register(); // decision 0173: its edges with its neighbours'
			set_process_internal(true);
			enter_usec = OS::get_singleton()->get_ticks_usec() - t0;
			static const bool timing = OS::get_singleton()->has_environment("FELLOW_TERRAIN_TIMING");
			if (timing) {
				print_line(vformat("FellowTerrain3D %s entered: data %d us, material and instances %d us, regions %d us", get_name(), int64_t(t1 - t0), int64_t(t2 - t1), int64_t(enter_usec - (t2 - t0))));
			}
		} break;
		case NOTIFICATION_EXIT_WORLD: {
			_region_unregister();
			_vt_free(); // its slots back to the shared atlas
			set_process_internal(false);
			_clear_foliage(true);
			foliage_dirty = true;
			_free_instances();
			_free_collision();
		} break;
		case NOTIFICATION_TRANSFORM_CHANGED: {
			_update_transforms();
		} break;
		case NOTIFICATION_VISIBILITY_CHANGED: {
			_update_instance_settings();
		} break;
		case NOTIFICATION_INTERNAL_PROCESS: {
			const uint64_t t0 = OS::get_singleton()->get_ticks_usec();
			_process_lod();
			if (_vt_active()) {
				_process_vt(_find_camera());
			}
			if (!foliage.is_empty() || !foliage_cells.is_empty()) {
				Camera3D *cam = _find_camera();
				if (cam && map_w >= 2) {
					_process_foliage(get_global_transform().affine_inverse().xform(cam->get_global_position()));
				}
			}
			const uint64_t dt = OS::get_singleton()->get_ticks_usec() - t0;
			process_usec_total += dt;
			process_usec_max = MAX(process_usec_max, dt);
			process_usec_last = dt;
			process_frames++;
		} break;
	}
}

void FellowTerrain3D::fellow_bake_shader_codes(Vector<String> &r_codes) {
	r_codes.push_back(_terrain_shader_code());
	r_codes.push_back(_terrain_shader_code(true)); // the patches over holes (decision 0172)
	r_codes.push_back(_terrain_shader_code(false, true)); // from a virtual texture (decision 0178)
	r_codes.push_back(_terrain_shader_code(true, true));
}

void FellowTerrain3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_heightmap", "image"), &FellowTerrain3D::set_heightmap);
	ClassDB::bind_method(D_METHOD("get_heightmap"), &FellowTerrain3D::get_heightmap);
	ClassDB::bind_method(D_METHOD("set_splat_map", "image"), &FellowTerrain3D::set_splat_map);
	ClassDB::bind_method(D_METHOD("get_splat_map"), &FellowTerrain3D::get_splat_map);
	ClassDB::bind_method(D_METHOD("set_splat_map_2", "image"), &FellowTerrain3D::set_splat_map_2);
	ClassDB::bind_method(D_METHOD("get_splat_map_2"), &FellowTerrain3D::get_splat_map_2);
	ClassDB::bind_method(D_METHOD("set_hole_map", "image"), &FellowTerrain3D::set_hole_map);
	ClassDB::bind_method(D_METHOD("get_hole_map"), &FellowTerrain3D::get_hole_map);
	ClassDB::bind_method(D_METHOD("set_layers", "layers"), &FellowTerrain3D::set_layers);
	ClassDB::bind_method(D_METHOD("get_layers"), &FellowTerrain3D::get_layers);
	ClassDB::bind_method(D_METHOD("set_vertex_spacing", "metres"), &FellowTerrain3D::set_vertex_spacing);
	ClassDB::bind_method(D_METHOD("get_vertex_spacing"), &FellowTerrain3D::get_vertex_spacing);
	ClassDB::bind_method(D_METHOD("set_patch_size", "quads"), &FellowTerrain3D::set_patch_size);
	ClassDB::bind_method(D_METHOD("get_patch_size"), &FellowTerrain3D::get_patch_size);
	ClassDB::bind_method(D_METHOD("set_lod_distance", "metres"), &FellowTerrain3D::set_lod_distance);
	ClassDB::bind_method(D_METHOD("get_lod_distance"), &FellowTerrain3D::get_lod_distance);
	ClassDB::bind_method(D_METHOD("set_morph_ratio", "ratio"), &FellowTerrain3D::set_morph_ratio);
	ClassDB::bind_method(D_METHOD("get_morph_ratio"), &FellowTerrain3D::get_morph_ratio);
	ClassDB::bind_method(D_METHOD("set_height_blend", "blend"), &FellowTerrain3D::set_height_blend);
	ClassDB::bind_method(D_METHOD("get_height_blend"), &FellowTerrain3D::get_height_blend);
	ClassDB::bind_method(D_METHOD("set_macro_variation", "variation"), &FellowTerrain3D::set_macro_variation);
	ClassDB::bind_method(D_METHOD("get_macro_variation"), &FellowTerrain3D::get_macro_variation);
	ClassDB::bind_method(D_METHOD("set_virtual_texture", "enable"), &FellowTerrain3D::set_virtual_texture);
	ClassDB::bind_method(D_METHOD("is_virtual_texture"), &FellowTerrain3D::is_virtual_texture);
	ClassDB::bind_method(D_METHOD("set_virtual_texture_texels_per_meter", "texels"), &FellowTerrain3D::set_virtual_texture_texels_per_meter);
	ClassDB::bind_method(D_METHOD("get_virtual_texture_texels_per_meter"), &FellowTerrain3D::get_virtual_texture_texels_per_meter);
	ClassDB::bind_method(D_METHOD("set_virtual_texture_lod_bias", "bias"), &FellowTerrain3D::set_virtual_texture_lod_bias);
	ClassDB::bind_method(D_METHOD("get_virtual_texture_lod_bias"), &FellowTerrain3D::get_virtual_texture_lod_bias);
	ClassDB::bind_method(D_METHOD("is_virtual_texture_active"), &FellowTerrain3D::is_virtual_texture_active);
	ClassDB::bind_method(D_METHOD("get_virtual_texture_stats"), &FellowTerrain3D::get_virtual_texture_stats);
	ClassDB::bind_method(D_METHOD("set_debug_view", "view"), &FellowTerrain3D::set_debug_view);
	ClassDB::bind_method(D_METHOD("get_debug_view"), &FellowTerrain3D::get_debug_view);
	ClassDB::bind_method(D_METHOD("set_cast_shadows", "enable"), &FellowTerrain3D::set_cast_shadows);
	ClassDB::bind_method(D_METHOD("is_casting_shadows"), &FellowTerrain3D::is_casting_shadows);
	ClassDB::bind_method(D_METHOD("set_render_layer_mask", "mask"), &FellowTerrain3D::set_render_layer_mask);
	ClassDB::bind_method(D_METHOD("get_render_layer_mask"), &FellowTerrain3D::get_render_layer_mask);
	ClassDB::bind_method(D_METHOD("set_collision_enabled", "enable"), &FellowTerrain3D::set_collision_enabled);
	ClassDB::bind_method(D_METHOD("is_collision_enabled"), &FellowTerrain3D::is_collision_enabled);
	ClassDB::bind_method(D_METHOD("set_collision_layer", "layer"), &FellowTerrain3D::set_collision_layer);
	ClassDB::bind_method(D_METHOD("get_collision_layer"), &FellowTerrain3D::get_collision_layer);
	ClassDB::bind_method(D_METHOD("set_collision_mask", "mask"), &FellowTerrain3D::set_collision_mask);
	ClassDB::bind_method(D_METHOD("get_collision_mask"), &FellowTerrain3D::get_collision_mask);
	ClassDB::bind_method(D_METHOD("set_collision_region_size", "cells"), &FellowTerrain3D::set_collision_region_size);
	ClassDB::bind_method(D_METHOD("get_collision_region_size"), &FellowTerrain3D::get_collision_region_size);

	ClassDB::bind_method(D_METHOD("set_region_group", "group"), &FellowTerrain3D::set_region_group);
	ClassDB::bind_method(D_METHOD("get_region_group"), &FellowTerrain3D::get_region_group);
	ClassDB::bind_method(D_METHOD("get_region_neighbors"), &FellowTerrain3D::get_region_neighbors);
	ClassDB::bind_method(D_METHOD("make_proxy_arrays", "quads"), &FellowTerrain3D::make_proxy_arrays);
	ClassDB::bind_method(D_METHOD("split_into_regions", "region_quads", "directory", "streamer"), &FellowTerrain3D::split_into_regions, DEFVAL(Variant()));
	ClassDB::bind_method(D_METHOD("set_foliage", "foliage"), &FellowTerrain3D::set_foliage);
	ClassDB::bind_method(D_METHOD("get_foliage"), &FellowTerrain3D::get_foliage);
	ClassDB::bind_method(D_METHOD("set_foliage_cells_per_frame", "cells"), &FellowTerrain3D::set_foliage_cells_per_frame);
	ClassDB::bind_method(D_METHOD("get_foliage_cells_per_frame"), &FellowTerrain3D::get_foliage_cells_per_frame);

	ClassDB::bind_method(D_METHOD("update_heightmap"), &FellowTerrain3D::update_heightmap);
	ClassDB::bind_method(D_METHOD("sculpt", "global_position", "radius", "strength", "mode", "target_height"), &FellowTerrain3D::sculpt, DEFVAL(0.0f));
	ClassDB::bind_method(D_METHOD("paint", "global_position", "radius", "layer", "strength"), &FellowTerrain3D::paint);
	ClassDB::bind_method(D_METHOD("blit_heightmap_region", "region", "position"), &FellowTerrain3D::blit_heightmap_region);
	ClassDB::bind_method(D_METHOD("blit_splat_region", "map", "region", "position"), &FellowTerrain3D::blit_splat_region);
	ClassDB::bind_method(D_METHOD("paint_holes", "global_position", "radius", "hole"), &FellowTerrain3D::paint_holes);
	ClassDB::bind_method(D_METHOD("blit_hole_region", "region", "position"), &FellowTerrain3D::blit_hole_region);
	ClassDB::bind_method(D_METHOD("is_hole", "global_position"), &FellowTerrain3D::is_hole);
	ClassDB::bind_method(D_METHOD("bake_foliage_impostors", "directory", "frames", "resolution"), &FellowTerrain3D::bake_foliage_impostors, DEFVAL(8), DEFVAL(128));
	ClassDB::bind_method(D_METHOD("is_baking_impostors"), &FellowTerrain3D::is_baking_impostors);
	ClassDB::bind_method(D_METHOD("get_height", "global_position"), &FellowTerrain3D::get_height);
	ClassDB::bind_method(D_METHOD("get_normal", "global_position"), &FellowTerrain3D::get_normal);
	ClassDB::bind_method(D_METHOD("get_layer_weights", "global_position"), &FellowTerrain3D::get_layer_weights);
	ClassDB::bind_method(D_METHOD("get_aabb"), &FellowTerrain3D::get_aabb);
	ClassDB::bind_method(D_METHOD("get_material"), &FellowTerrain3D::get_material);
	ClassDB::bind_method(D_METHOD("get_stats"), &FellowTerrain3D::get_stats);
	ClassDB::bind_static_method("FellowTerrain3D", D_METHOD("heightmap_from_image", "image", "min_height", "max_height"), &FellowTerrain3D::heightmap_from_image);

	ADD_GROUP("Data", "");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "heightmap", PROPERTY_HINT_RESOURCE_TYPE, "Image"), "set_heightmap", "get_heightmap");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "vertex_spacing", PROPERTY_HINT_RANGE, "0.01,16,0.01,or_greater,suffix:m"), "set_vertex_spacing", "get_vertex_spacing");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "splat_map", PROPERTY_HINT_RESOURCE_TYPE, "Image"), "set_splat_map", "get_splat_map");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "splat_map_2", PROPERTY_HINT_RESOURCE_TYPE, "Image"), "set_splat_map_2", "get_splat_map_2");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "hole_map", PROPERTY_HINT_RESOURCE_TYPE, "Image"), "set_hole_map", "get_hole_map");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "layers", PROPERTY_HINT_ARRAY_TYPE, MAKE_RESOURCE_TYPE_HINT("FellowTerrainLayer")), "set_layers", "get_layers");
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "region_group"), "set_region_group", "get_region_group");
	ADD_GROUP("Material", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "height_blend", PROPERTY_HINT_RANGE, "0,2,0.01"), "set_height_blend", "get_height_blend");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "macro_variation", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_macro_variation", "get_macro_variation");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "virtual_texture"), "set_virtual_texture", "is_virtual_texture");
	ADD_GROUP("Virtual Texture", "virtual_texture_");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "virtual_texture_texels_per_meter", PROPERTY_HINT_RANGE, "1,512,1,exp"), "set_virtual_texture_texels_per_meter", "get_virtual_texture_texels_per_meter");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "virtual_texture_lod_bias", PROPERTY_HINT_RANGE, "-2,4,0.05"), "set_virtual_texture_lod_bias", "get_virtual_texture_lod_bias");
	ADD_GROUP("Foliage", "foliage");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "foliage", PROPERTY_HINT_ARRAY_TYPE, MAKE_RESOURCE_TYPE_HINT("FellowTerrainFoliage")), "set_foliage", "get_foliage");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "foliage_cells_per_frame", PROPERTY_HINT_RANGE, "1,256,1"), "set_foliage_cells_per_frame", "get_foliage_cells_per_frame");
	ADD_GROUP("Level of Detail", "");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "patch_size", PROPERTY_HINT_ENUM, "8:8,16:16,32:32,64:64"), "set_patch_size", "get_patch_size");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "lod_distance", PROPERTY_HINT_RANGE, "0,1000,0.1,or_greater,suffix:m"), "set_lod_distance", "get_lod_distance");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "morph_ratio", PROPERTY_HINT_RANGE, "0.05,0.95,0.01"), "set_morph_ratio", "get_morph_ratio");
	ADD_GROUP("Rendering", "");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "cast_shadows"), "set_cast_shadows", "is_casting_shadows");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "render_layer_mask", PROPERTY_HINT_LAYERS_3D_RENDER), "set_render_layer_mask", "get_render_layer_mask");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "debug_view", PROPERTY_HINT_ENUM, "Off,Levels of Detail,Virtual Texture"), "set_debug_view", "get_debug_view");
	ADD_GROUP("Collision", "collision_");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "collision_enabled"), "set_collision_enabled", "is_collision_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "collision_layer", PROPERTY_HINT_LAYERS_3D_PHYSICS), "set_collision_layer", "get_collision_layer");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "collision_mask", PROPERTY_HINT_LAYERS_3D_PHYSICS), "set_collision_mask", "get_collision_mask");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "collision_region_size", PROPERTY_HINT_RANGE, "16,4096,1,suffix:cells"), "set_collision_region_size", "get_collision_region_size");

	ADD_SIGNAL(MethodInfo("foliage_impostors_baked", PropertyInfo(Variant::PACKED_STRING_ARRAY, "paths")));

	BIND_ENUM_CONSTANT(SCULPT_RAISE);
	BIND_ENUM_CONSTANT(SCULPT_LOWER);
	BIND_ENUM_CONSTANT(SCULPT_SMOOTH);
	BIND_ENUM_CONSTANT(SCULPT_FLATTEN);
	BIND_ENUM_CONSTANT(DEBUG_VIEW_OFF);
	BIND_ENUM_CONSTANT(DEBUG_VIEW_LEVELS);
	BIND_ENUM_CONSTANT(DEBUG_VIEW_VIRTUAL_TEXTURE);
}

FellowTerrain3D::FellowTerrain3D() {
	set_notify_transform(true);
}

FellowTerrain3D::~FellowTerrain3D() {
	_region_unregister(); // (left the world before: a safeguard)
	_vt_free();
	_clear_foliage(true);
	_free_instances();
	_free_collision();
}

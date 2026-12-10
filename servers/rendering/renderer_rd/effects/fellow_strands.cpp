/**************************************************************************/
/*  fellow_strands.cpp                                                    */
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

#include "fellow_strands.h"

#include "fellow_camera_relative.h"

#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "servers/rendering/renderer_rd/effects/fellow_weather.h"
#include "servers/rendering/renderer_rd/environment/gi.h"
#include "servers/rendering/renderer_rd/framebuffer_cache_rd.h"
#include "servers/rendering/renderer_rd/renderer_scene_render_rd.h"
#include "servers/rendering/renderer_rd/storage_rd/light_storage.h"
#include "servers/rendering/renderer_rd/storage_rd/texture_storage.h"
#include "servers/rendering/renderer_rd/uniform_set_cache_rd.h"
#include "servers/rendering/rendering_server_globals.h"

namespace RendererRD {

FellowStrands *FellowStrands::singleton = nullptr;
SafeNumeric<uint32_t> FellowStrands::next_id;

static constexpr uint32_t STRANDS_ACCUM_STRIDE = 8; // fellow_strands.glsl's ACCUM_STRIDE
static constexpr uint32_t STRANDS_POINT_BYTES = 32; // fellow_strands.glsl's StrandPoint
static constexpr int32_t STRANDS_TILE = 16; // fellow_strands.glsl's TILE_SIZE
static constexpr float STRANDS_SEGMENT_PIXELS = 8.0f;
static constexpr float STRANDS_DEPTH_COVERAGE = 0.5f; // decision 0420

static void _fellow_strands_store_matrix(const Projection &p_m, float *r_dst) {
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			r_dst[i * 4 + j] = p_m.columns[i][j];
		}
	}
}

FellowStrands *FellowStrands::get_singleton() {
	if (!singleton && RD::get_singleton()) {
		singleton = memnew(FellowStrands);
	}
	return singleton;
}

void FellowStrands::finalize() {
	if (singleton) {
		memdelete(singleton);
		singleton = nullptr;
	}
}

uint32_t FellowStrands::allocate_id() {
	return next_id.increment();
}

FellowStrands::FellowStrands() {
	Vector<String> modes;
	modes.push_back("\n#define MODE_CLEAR\n");
	modes.push_back("\n#define MODE_POINTS\n");
	modes.push_back("\n#define MODE_POINTS\n#define FELLOW_RADIANCE_ARRAY\n");
	modes.push_back("\n#define MODE_DEPTH\n");
	modes.push_back("\n#define MODE_ACCUM\n");
	modes.push_back("\n#define MODE_BIN_CLEAR\n");
	modes.push_back("\n#define MODE_BIN_COUNT\n");
	modes.push_back("\n#define MODE_BIN_SCAN\n");
	modes.push_back("\n#define MODE_BIN_SCATTER\n");
	modes.push_back("\n#define MODE_TILE\n");
	modes.push_back("\n#define MODE_TILE_DENSE_DEPTH\n");
	modes.push_back("\n#define MODE_TILE_DENSE_ACCUM\n");
	modes.push_back("\n#define MODE_COMPOSITE\n");
	const uint32_t max_directional = RendererRD::LightStorage::get_singleton() ? RendererRD::LightStorage::get_singleton()->get_max_directional_lights() : 8;
	shader.initialize(modes, "\n#define MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS " + itos(max_directional) + "\n#define SDFGI_OCT_SIZE " + itos(GI::SDFGI::LIGHTPROBE_OCT_SIZE) + "\n");
	version = shader.version_create();
	for (int i = 0; i < MODE_MAX; i++) {
		pipelines[i] = RD::get_singleton()->compute_pipeline_create(shader.version_get_shader(version, i));
	}
	// Decision 0420: the strands' depth (a full-screen triangle over their rectangle, reverse-Z: the nearer kept).
	{
		Vector<String> depth_modes;
		depth_modes.push_back("\n");
		depth_modes.push_back("\n#define MODE_COLOR\n"); // milestone 382: the composite into a colour attachment (Mobile)
		depth_shader.initialize(depth_modes);
		depth_version = depth_shader.version_create();
		RD::PipelineDepthStencilState dss;
		dss.enable_depth_test = true;
		dss.depth_compare_operator = RD::COMPARE_OP_GREATER_OR_EQUAL;
		dss.enable_depth_write = true;
		depth_pipeline.setup(depth_shader.version_get_shader(depth_version, 0), RD::RENDER_PRIMITIVE_TRIANGLES, RD::PipelineRasterizationState(), RD::PipelineMultisampleState(), dss, RD::PipelineColorBlendState(), 0);
	}
	Vector<uint8_t> zeros;
	zeros.resize(sizeof(FrameUBO));
	zeros.fill(0);
	frame_ubo = RD::get_singleton()->uniform_buffer_create(sizeof(FrameUBO), zeros);
	RD::SamplerState ss;
	ss.mag_filter = RD::SAMPLER_FILTER_LINEAR;
	ss.min_filter = RD::SAMPLER_FILTER_LINEAR;
	ss.repeat_u = RD::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
	ss.repeat_v = RD::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
	ss.repeat_w = RD::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
	linear_sampler = RD::get_singleton()->sampler_create(ss);
	ss.mip_filter = RD::SAMPLER_FILTER_LINEAR;
	linear_mip_sampler = RD::get_singleton()->sampler_create(ss);
	{
		RD::SamplerState rs;
		rs.mag_filter = RD::SAMPLER_FILTER_LINEAR;
		rs.min_filter = RD::SAMPLER_FILTER_LINEAR;
		rs.repeat_u = RD::SAMPLER_REPEAT_MODE_REPEAT;
		rs.repeat_v = RD::SAMPLER_REPEAT_MODE_REPEAT;
		linear_repeat_sampler = RD::get_singleton()->sampler_create(rs); // decision 0423: the wind's gusts (tiling)
	}
	ss.mag_filter = RD::SAMPLER_FILTER_NEAREST;
	ss.min_filter = RD::SAMPLER_FILTER_NEAREST;
	ss.mip_filter = RD::SAMPLER_FILTER_NEAREST;
	nearest_sampler = RD::get_singleton()->sampler_create(ss);
}

FellowStrands::~FellowStrands() {
	for (KeyValue<uint32_t, Set> &kv : sets) {
		if (kv.value.strand_buffer.is_valid()) {
			RD::get_singleton()->free_rid(kv.value.strand_buffer);
		}
		if (kv.value.ubo.is_valid()) {
			RD::get_singleton()->free_rid(kv.value.ubo);
		}
	}
	sets.clear();
	RID rids[] = { frame_ubo, accum, points, tiles, tile_list, tile_chunks, nearest_sampler, linear_sampler, linear_mip_sampler, linear_repeat_sampler, vsm_dummy_pool, vsm_dummy_buffer, velocity_dummy, weather_dummy, sdfgi_dummy };
	for (RID r : rids) {
		if (r.is_valid()) {
			RD::get_singleton()->free_rid(r);
		}
	}
	depth_pipeline.clear();
	depth_shader.version_free(depth_version);
	shader.version_free(version);
}

RID FellowStrands::_vsm_dummy_pool() {
	if (!vsm_dummy_pool.is_valid()) {
		RD::TextureFormat tf;
		tf.format = RD::DATA_FORMAT_R32_UINT;
		tf.width = 1;
		tf.height = 1;
		tf.usage_bits = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_CAN_UPDATE_BIT;
		Vector<uint8_t> zero;
		zero.resize(4);
		zero.fill(0);
		vsm_dummy_pool = RD::get_singleton()->texture_create(tf, RD::TextureView(), { zero });
	}
	return vsm_dummy_pool;
}

RID FellowStrands::_vsm_dummy_buffer() {
	if (!vsm_dummy_buffer.is_valid()) {
		Vector<uint8_t> zeros;
		zeros.resize(512);
		zeros.fill(0);
		vsm_dummy_buffer = RD::get_singleton()->storage_buffer_create(512, zeros);
	}
	return vsm_dummy_buffer;
}

RID FellowStrands::_velocity_dummy() {
	if (!velocity_dummy.is_valid()) {
		RD::TextureFormat tf;
		tf.format = RD::DATA_FORMAT_R16G16_SFLOAT;
		tf.width = 1;
		tf.height = 1;
		tf.usage_bits = RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_SAMPLING_BIT;
		velocity_dummy = RD::get_singleton()->texture_create(tf, RD::TextureView());
	}
	return velocity_dummy;
}

void FellowStrands::set_strands(uint32_t p_id, const Vector<uint8_t> &p_strands) {
	Set &s = sets[p_id];
	const uint32_t count = uint32_t(p_strands.size() / 32);
	if (s.strand_buffer.is_valid() && s.strand_capacity < count) {
		RD::get_singleton()->free_rid(s.strand_buffer);
		s.strand_buffer = RID();
	}
	if (!s.strand_buffer.is_valid()) {
		s.strand_capacity = MAX(count, 1u);
		Vector<uint8_t> init;
		init.resize(s.strand_capacity * 32);
		init.fill(0);
		s.strand_buffer = RD::get_singleton()->storage_buffer_create(s.strand_capacity * 32, init);
	}
	if (count > 0) {
		RD::get_singleton()->buffer_update(s.strand_buffer, 0, count * 32, p_strands.ptr());
	}
	s.strands = count;
	if (!s.ubo.is_valid()) {
		Vector<uint8_t> zeros;
		zeros.resize(sizeof(SetUBO));
		zeros.fill(0);
		s.ubo = RD::get_singleton()->uniform_buffer_create(sizeof(SetUBO), zeros);
	}
}

void FellowStrands::set_frame(uint32_t p_id, RID p_guides, const SetUBO &p_params, const AABB &p_aabb, bool p_visible, uint32_t p_layers) {
	Set *s = sets.getptr(p_id);
	if (!s) {
		return; // (the strands come first)
	}
	s->guides = p_guides;
	s->params = p_params;
	s->params.info[3] = MIN(p_params.info[3], int32_t(s->strands));
	s->aabb = p_aabb;
	s->visible = p_visible;
	s->layers = p_layers;
	s->frame = frames;
	// (its uniform buffer written by begin_frame(): this frame's segments and lights)
}

void FellowStrands::set_grass(uint32_t p_id, const Vector<uint8_t> &p_tufts, const SetUBO &p_params, const AABB &p_aabb, uint32_t p_layers) {
	set_strands(p_id, p_tufts);
	Set &s = sets[p_id];
	const uint32_t tufts = s.strands;
	s.grass = true;
	s.params = p_params;
	s.params.grass[0] = 1;
	s.params.grass[1] = MAX(s.params.grass[1], 1);
	// (strands: the blades)
	s.strands = tufts * uint32_t(s.params.grass[1]);
	s.params.info[3] = int32_t(s.strands);
	s.guides = RID();
	s.aabb = p_aabb;
	s.layers = p_layers;
	s.visible = true;
}

void FellowStrands::set_grass_visible(uint32_t p_id, bool p_visible, uint32_t p_layers) {
	if (Set *s = sets.getptr(p_id)) {
		s->visible = p_visible;
		s->layers = p_layers;
	}
}

void FellowStrands::free_set(uint32_t p_id) {
	Set *s = sets.getptr(p_id);
	if (!s) {
		return;
	}
	if (s->strand_buffer.is_valid()) {
		RD::get_singleton()->free_rid(s->strand_buffer);
	}
	if (s->ubo.is_valid()) {
		RD::get_singleton()->free_rid(s->ubo);
	}
	sets.erase(p_id);
}

bool FellowStrands::begin_frame(const FrameParams &p_frame) {
	frames++;
	frame_active = false;
	frame_sets.clear();
	frame = p_frame;
	if (sets.is_empty() || p_frame.size.x <= 0 || p_frame.size.y <= 0) {
		return false;
	}
	// The sets in view and their screen rectangle (their boxes' corners projected; a box reaching behind the camera
	// takes the whole screen).
	const Vector3 cam = p_frame.camera_position;
	const Projection vp_rel = fellow_view_projection_relative(p_frame.view_projection, cam);
	Rect2i rect;
	bool rect_any = false;
	bool rect_full = false;
	TextureStorage *ts = TextureStorage::get_singleton();
	// The positional lights of the scene shader's buffers this frame (decision 0419).
	if (LightStorage *ls = LightStorage::get_singleton()) {
		ls->fellow_get_positional_spheres(false, light_spheres[0], light_masks[0]);
		ls->fellow_get_positional_spheres(true, light_spheres[1], light_masks[1]);
	}
	if (p_frame.omni_lights.is_null()) {
		light_spheres[0].clear();
	}
	if (p_frame.spot_lights.is_null()) {
		light_spheres[1].clear();
	}
	for (KeyValue<uint32_t, Set> &kv : sets) {
		Set &s = kv.value;
		if (!s.visible || s.strands == 0 || s.params.info[3] <= 0) {
			continue;
		}
		if (s.grass) {
			// Decision 0422: beyond its blades' range from the camera, nothing to draw.
			const Vector3 nearest = p_frame.camera_position.clamp(s.aabb.position, s.aabb.position + s.aabb.size);
			if (nearest.distance_to(p_frame.camera_position) > s.params.grass_range[0]) {
				continue;
			}
		} else if (s.guides.is_null() || !ts->texture_get_rd_texture(s.guides).is_valid()) {
			continue;
		}
		Vector2 smin(1e30, 1e30);
		Vector2 smax(-1e30, -1e30);
		bool behind = false;
		int outside[6] = { 0, 0, 0, 0, 0, 0 };
		for (int i = 0; i < 8; i++) {
			const Vector3 p = s.aabb.get_endpoint(i) - cam;
			const Vector4 c = vp_rel.xform(Vector4(p.x, p.y, p.z, 1.0f));
			outside[0] += c.x < -c.w ? 1 : 0;
			outside[1] += c.x > c.w ? 1 : 0;
			outside[2] += c.y < -c.w ? 1 : 0;
			outside[3] += c.y > c.w ? 1 : 0;
			outside[4] += c.w <= 1e-4f ? 1 : 0;
			if (c.w <= 1e-4f) {
				behind = true;
				continue;
			}
			const Vector2 ndc(c.x / c.w, c.y / c.w);
			const Vector2 px((ndc.x * 0.5f + 0.5f) * p_frame.size.x, (ndc.y * 0.5f + 0.5f) * p_frame.size.y);
			smin = smin.min(px);
			smax = smax.max(px);
		}
		bool culled = false;
		for (int k = 0; k < 5; k++) {
			culled = culled || outside[k] == 8;
		}
		if (culled) {
			continue;
		}
		frame_sets.push_back(kv.key);
		// The segments a strand is drawn with: about one every SEGMENT_PIXELS of the hair's size on the screen, at least 4
		// (far hair drawn with fewer: its strands are a few pixels long), at most the node's.
		int32_t segments = s.params.info2[0];
		if (behind) {
			rect_full = true;
		} else {
			const Rect2i r(Point2i(int(Math::floor(smin.x)) - 2, int(Math::floor(smin.y)) - 2), Size2i(int(Math::ceil(smax.x - smin.x)) + 5, int(Math::ceil(smax.y - smin.y)) + 5));
			rect = rect_any ? rect.merge(r) : r;
			rect_any = true;
			const float extent = MAX(smax.x - smin.x, smax.y - smin.y);
			segments = CLAMP(int32_t(Math::ceil(extent / STRANDS_SEGMENT_PIXELS)), MIN(4, s.params.info2[0]), s.params.info2[0]);
		}
		s.draw_segments = segments;
		SetUBO u = s.params;
		u.info2[0] = segments;
		u.grass_range[2] = p_frame.time;
		u.grass_range[3] = p_frame.time - p_frame.time_step;
		// The omni and spot lights whose range reaches the hair's bounding sphere (view space) and whose cull mask has
		// its layers: the first MAX_SET_LIGHTS in their buffers' order (nearest the camera first).
		const Vector3 center = p_frame.view.xform(s.aabb.get_center());
		const float radius = s.aabb.size.length() * 0.5f;
		int32_t count = 0;
		for (int kind = 0; kind < 2 && count < MAX_SET_LIGHTS; kind++) {
			for (uint32_t i = 0; i < light_spheres[kind].size() && count < MAX_SET_LIGHTS; i++) {
				const Vector4 &l = light_spheres[kind][i];
				if (!(light_masks[kind][i] & s.layers) || l.w <= 0.0f) {
					continue;
				}
				if (Vector3(l.x, l.y, l.z).distance_to(center) > l.w + radius) {
					continue;
				}
				u.lights[count++] = int32_t(i) | (kind == 1 ? SPOT_LIGHT : 0);
			}
		}
		u.info2[3] = count;
		RD::get_singleton()->buffer_update(s.ubo, 0, sizeof(SetUBO), &u);
	}
	if (frame_sets.is_empty()) {
		return false;
	}
	const Rect2i screen(Point2i(), p_frame.size);
	frame_rect = rect_full ? screen : rect.intersection(screen);
	if (frame_rect.size.x <= 0 || frame_rect.size.y <= 0) {
		return false;
	}

	FrameUBO u;
	memset(&u, 0, sizeof(FrameUBO));
	// Relative to the camera (milestone 103): the camera at the origin; the guides' world points less its position.
	_fellow_strands_store_matrix(vp_rel, u.view_projection);
	_fellow_strands_store_matrix(Projection(fellow_transform_relative(p_frame.view, cam)), u.view);
	_fellow_strands_store_matrix(fellow_view_projection_relative(p_frame.motion_current, cam), u.motion_current);
	_fellow_strands_store_matrix(fellow_view_projection_relative(p_frame.motion_previous, cam), u.motion_previous);
	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 3; j++) {
			u.sky_xform[i * 4 + j] = p_frame.sky_xform.rows[j][i];
		}
	}
	u.sky_xform[15] = 1.0f;
	u.camera_position[0] = cam.x;
	u.camera_position[1] = cam.y;
	u.camera_position[2] = cam.z;
	// Pixels per unit of x / w: a strand of width w at view depth z is w * this / z pixels wide.
	u.camera_position[3] = 0.5f * float(p_frame.size.y) * Math::abs(p_frame.projection.columns[1][1]);
	u.lights[0] = p_frame.directional_lights.is_valid() ? int32_t(p_frame.directional_lights_count) : 0;
	u.lights[1] = p_frame.positional_shadow_atlas.is_valid() ? 1 : 0;
	u.lights[2] = (p_frame.sdfgi_ubo.is_valid() && p_frame.sdfgi_lightprobes.is_valid() && p_frame.sdfgi_occlusion.is_valid()) ? 1 : 0;
	u.ambient_color[0] = p_frame.ambient_color.r;
	u.ambient_color[1] = p_frame.ambient_color.g;
	u.ambient_color[2] = p_frame.ambient_color.b;
	u.ambient_color[3] = p_frame.ambient_color.a;
	u.sky_params[0] = p_frame.use_ambient ? 1.0f : 0.0f;
	u.sky_params[1] = (p_frame.use_sky && p_frame.radiance.is_valid()) ? 1.0f : 0.0f;
	u.sky_params[2] = p_frame.sky_factor;
	u.sky_params[3] = p_frame.radiance_level;
	u.radiance_border[0] = p_frame.radiance_border[0];
	u.radiance_border[1] = p_frame.radiance_border[1];
	u.sizes[0] = p_frame.size.x;
	u.sizes[1] = p_frame.size.y;
	u.sizes[2] = frame_rect.position.x;
	u.sizes[3] = frame_rect.position.y;
	u.rect[0] = frame_rect.size.x;
	u.rect[1] = frame_rect.size.y;
	u.rect[2] = int32_t(p_frame.frame & 0x7fffffff);
	u.rect[3] = (p_frame.shadows && p_frame.directional_lights.is_valid() && p_frame.shadow_atlas.is_valid()) ? 1 : 0;
	if (u.rect[3] != 0 && p_frame.vsm_pool.is_valid() && p_frame.vsm_buffer.is_valid()) {
		u.rect[3] |= 2;
	}
	if (p_frame.velocity.is_valid()) {
		u.rect[3] |= 4;
	}
	// The environment's fog and the volumetric fog (decision 0421).
	u.fog_color[0] = p_frame.fog_light.r;
	u.fog_color[1] = p_frame.fog_light.g;
	u.fog_color[2] = p_frame.fog_light.b;
	u.fog_color[3] = p_frame.fog_density;
	u.fog_height[0] = p_frame.fog_height;
	u.fog_height[1] = p_frame.fog_height_density;
	u.fog_height[2] = p_frame.fog_sun_scatter;
	u.fog_height[3] = p_frame.fog_aerial_perspective;
	u.fog_depth[0] = p_frame.fog_depth_begin;
	u.fog_depth[1] = p_frame.fog_depth_end;
	u.fog_depth[2] = p_frame.fog_depth_curve;
	u.fog_depth[3] = float(p_frame.fog_mode);
	u.volumetric_fog[0] = p_frame.volumetric_fog.is_valid() ? 1.0f : 0.0f;
	u.volumetric_fog[1] = p_frame.volumetric_fog_inv_length;
	u.volumetric_fog[2] = p_frame.volumetric_fog_detail_spread;
	u.fog_range[0] = p_frame.z_near;
	u.fog_range[1] = p_frame.z_far;
	RD::get_singleton()->buffer_update(frame_ubo, 0, sizeof(FrameUBO), &u);

	// The accumulation over the rectangle only (32 bytes a pixel), grown as needed.
	const uint32_t pixels = uint32_t(frame_rect.size.x) * uint32_t(frame_rect.size.y);
	if (!accum.is_valid() || accum_pixels < pixels) {
		if (accum.is_valid()) {
			RD::get_singleton()->free_rid(accum);
		}
		accum_pixels = MIN(pixels + pixels / 4, uint32_t(p_frame.size.x) * uint32_t(p_frame.size.y));
		accum_pixels = MAX(accum_pixels, pixels);
		accum = RD::get_singleton()->storage_buffer_create(accum_pixels * STRANDS_ACCUM_STRIDE * 4);
	}
	frame_active = true;
	return true;
}

void FellowStrands::render(RID p_color, RID p_depth, RID p_color_framebuffer, float p_luminance_multiplier) {
	if (!frame_active) {
		return;
	}
	frame_active = false;
	RD *rd = RD::get_singleton();
	TextureStorage *ts = TextureStorage::get_singleton();
	RENDER_TIMESTAMP("FellowEngine Strands");
	const bool array = RendererSceneRenderRD::get_singleton()->is_using_radiance_octmap_array();
	const Mode points_mode = array ? MODE_POINTS_ARRAY : MODE_POINTS;
	RID radiance = frame.radiance;
	if (radiance.is_null()) {
		radiance = ts->texture_rd_get_default(array ? TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK : TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
	}
	LightStorage *ls = LightStorage::get_singleton();
	const bool vsm = frame.vsm_pool.is_valid() && frame.vsm_buffer.is_valid();
	RID atlas = frame.shadow_atlas.is_valid() ? frame.shadow_atlas : ts->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_WHITE);

	// Decision 0423: FellowEngine's wind (the weather's block and gusts), for the grass's blades.
	RID weather_ubo;
	RID gusts;
	RID trample; // decision 0520
	if (FellowWeather *weather = FellowWeather::get_singleton_if_exists()) {
		weather_ubo = weather->get_uniform_buffer();
		gusts = weather->get_gust_texture();
		trample = weather->get_trample_texture();
	}
	if (trample.is_null()) {
		trample = ts->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
	}
	if (weather_ubo.is_null()) {
		if (weather_dummy.is_null()) {
			Vector<uint8_t> zeros;
			zeros.resize(sizeof(FellowWeather::UBO));
			zeros.fill(0);
			weather_dummy = rd->uniform_buffer_create(sizeof(FellowWeather::UBO), zeros);
		}
		weather_ubo = weather_dummy;
	}
	if (gusts.is_null()) {
		gusts = ts->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
	}
	// The frame's set 0 for a mode.
	auto frame_set = [&](Mode p_mode) -> RID {
		RID sh = shader.version_get_shader(version, p_mode);
		LocalVector<RD::Uniform> uniforms;
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, frame_ubo));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, accum));
		const bool point_mode = p_mode == MODE_POINTS || p_mode == MODE_POINTS_ARRAY;
		if (p_mode != MODE_CLEAR && p_mode != MODE_COMPOSITE) {
			// (each mode reads some of these: the sets are made from what its shader has)
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 2, Vector<RID>({ nearest_sampler, p_depth })));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 14, weather_ubo));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 15, Vector<RID>({ linear_repeat_sampler, gusts })));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 23, Vector<RID>({ nearest_sampler, trample })));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 19, points));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 20, tiles));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 21, tile_list));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 22, tile_chunks));
		}
		if (p_mode == MODE_COMPOSITE) {
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 3, p_color));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 9, frame.velocity.is_valid() ? frame.velocity : _velocity_dummy()));
		}
		if (point_mode) {
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 4, Vector<RID>({ linear_mip_sampler, radiance })));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 5, frame.directional_lights.is_valid() ? frame.directional_lights : ls->get_directional_light_buffer()));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 6, Vector<RID>({ linear_sampler, atlas })));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 7, vsm ? frame.vsm_pool : _vsm_dummy_pool()));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 8, vsm ? frame.vsm_buffer : _vsm_dummy_buffer()));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 10, frame.omni_lights.is_valid() ? frame.omni_lights : ls->get_omni_light_buffer()));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 11, frame.spot_lights.is_valid() ? frame.spot_lights : ls->get_spot_light_buffer()));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 12, Vector<RID>({ linear_sampler, frame.positional_shadow_atlas.is_valid() ? frame.positional_shadow_atlas : ts->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_DEPTH) })));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 13, Vector<RID>({ linear_sampler, frame.volumetric_fog.is_valid() ? frame.volumetric_fog : ts->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE) })));
			// Decision 0424: SDFGI's probes.
			const bool sdfgi = frame.sdfgi_ubo.is_valid() && frame.sdfgi_lightprobes.is_valid() && frame.sdfgi_occlusion.is_valid();
			if (!sdfgi && sdfgi_dummy.is_null()) {
				Vector<uint8_t> zeros;
				zeros.resize(512);
				zeros.fill(0);
				sdfgi_dummy = rd->uniform_buffer_create(512, zeros);
			}
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 16, sdfgi ? frame.sdfgi_ubo : sdfgi_dummy));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 17, Vector<RID>({ linear_sampler, sdfgi ? frame.sdfgi_lightprobes : ts->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE) })));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 18, Vector<RID>({ linear_sampler, sdfgi ? frame.sdfgi_occlusion : ts->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE) })));
		}
		return UniformSetCacheRD::get_singleton()->get_cache_vec(sh, 0, uniforms);
	};
	// A strand set's set 1 for a mode.
	auto strand_set = [&](Mode p_mode, const Set &p_set) -> RID {
		RID sh = shader.version_get_shader(version, p_mode);
		LocalVector<RD::Uniform> uniforms;
		const RID guides = p_set.grass ? ts->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_WHITE) : ts->texture_get_rd_texture(p_set.guides);
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest_sampler, guides })));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, p_set.strand_buffer));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 2, p_set.ubo));
		return UniformSetCacheRD::get_singleton()->get_cache_vec(sh, 1, uniforms);
	};

	// Milestone 288: the frame's points buffer, grown to hold every set's points.
	{
		uint64_t needed = 0;
		for (uint32_t id : frame_sets) {
			if (const Set *s = sets.getptr(id)) {
				needed += uint64_t(MAX(s->draw_segments, 1) + 1) * uint64_t(s->params.info[3]);
			}
		}
		needed = MAX(needed, uint64_t(1));
		if (needed > points_capacity) {
			if (points.is_valid()) {
				rd->free_rid(points);
			}
			points_capacity = uint32_t(MIN(needed + needed / 4, uint64_t(0x7FFFFFFF) / STRANDS_POINT_BYTES));
			points = rd->storage_buffer_create(points_capacity * STRANDS_POINT_BYTES);
		}
		// The tiled path's tiles (counts, fill, first entries) and entries (a segment crosses one to four tiles mostly).
		const Size2i grid = (frame_rect.size + Size2i(STRANDS_TILE - 1, STRANDS_TILE - 1)) / STRANDS_TILE;
		const uint32_t tile_words = MAX(uint32_t(grid.x * grid.y) * 4, 4u);
		if (tile_words > tiles_capacity) {
			if (tiles.is_valid()) {
				rd->free_rid(tiles);
			}
			tiles_capacity = tile_words + tile_words / 4;
			tiles = rd->storage_buffer_create(tiles_capacity * 4);
		}
		const uint64_t entries = MAX(needed * 6, uint64_t(1024));
		if (entries > tile_list_capacity) {
			if (tile_list.is_valid()) {
				rd->free_rid(tile_list);
			}
			tile_list_capacity = uint32_t(MIN(entries + entries / 4, uint64_t(0x7FFFFFFF) / 4));
			tile_list = rd->storage_buffer_create(tile_list_capacity * 4);
		}
		// Milestone 289: the dense tiles' chunks (the indirect dispatch's three words, then a chunk's tile each).
		tile_chunk = uint32_t(CLAMP(int(GLOBAL_GET_CACHED(int32_t, "rendering/fellow/strands/tile_chunk")), 256, 1 << 20));
		const uint32_t chunk_words = 3 + tile_list_capacity / tile_chunk + uint32_t(grid.x * grid.y);
		if (chunk_words > tile_chunks_capacity) {
			if (tile_chunks.is_valid()) {
				rd->free_rid(tile_chunks);
			}
			tile_chunks_capacity = chunk_words + chunk_words / 4;
			tile_chunks = rd->storage_buffer_create(tile_chunks_capacity * 4, {}, RD::STORAGE_BUFFER_USAGE_DISPATCH_INDIRECT);
		}
	}
	const bool tiled = GLOBAL_GET_CACHED(bool, "rendering/fellow/strands/tiled");
	const Size2i grid = (frame_rect.size + Size2i(STRANDS_TILE - 1, STRANDS_TILE - 1)) / STRANDS_TILE;
	const uint32_t grid_tiles = uint32_t(grid.x * grid.y);
	uint64_t drawn = 0;
	// Each set's points (p_points) or segments in one compute list, each set from its first point in the frame's buffer.
	auto per_set = [&](Mode p_mode, bool p_points) {
		RD::ComputeListID list = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(list, pipelines[p_mode]);
		rd->compute_list_bind_uniform_set(list, frame_set(p_mode), 0);
		uint32_t offset = 0;
		for (uint32_t id : frame_sets) {
			const Set *s = sets.getptr(id);
			if (!s) {
				continue;
			}
			const uint32_t strands = uint32_t(s->params.info[3]);
			const uint32_t segments = uint32_t(MAX(s->draw_segments, 1));
			uint32_t push[4] = { offset, tile_list_capacity, tile_chunks_capacity - 3, tile_chunk };
			rd->compute_list_bind_uniform_set(list, strand_set(p_mode, *s), 1);
			rd->compute_list_set_push_constant(list, push, sizeof(push));
			rd->compute_list_dispatch_threads(list, (p_points ? segments + 1 : segments) * strands, 1, 1);
			offset += (segments + 1) * strands;
		}
		rd->compute_list_end();
	};
	// One dispatch of a mode without a strand set.
	auto once = [&](Mode p_mode, uint32_t p_x, uint32_t p_y, bool p_groups) {
		RD::ComputeListID list = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(list, pipelines[p_mode]);
		rd->compute_list_bind_uniform_set(list, frame_set(p_mode), 0);
		if (p_mode != MODE_CLEAR) {
			uint32_t push[4] = { 0, tile_list_capacity, tile_chunks_capacity - 3, tile_chunk };
			rd->compute_list_set_push_constant(list, push, sizeof(push));
		}
		if (p_groups) {
			rd->compute_list_dispatch(list, p_x, p_y, 1);
		} else {
			rd->compute_list_dispatch_threads(list, p_x, p_y, 1);
		}
		rd->compute_list_end();
	};
	for (uint32_t id : frame_sets) {
		if (const Set *s = sets.getptr(id)) {
			drawn += uint64_t(MAX(s->draw_segments, 1)) * uint64_t(s->params.info[3]);
		}
	}
	// Milestone 288: the points (each placed, lit and moved once).
	RENDER_TIMESTAMP("FellowEngine Strands Points");
	per_set(points_mode, true);
	if (tiled) {
		// The segments binned into the rectangle's tiles, then rasterized a tile at a time in shared memory.
		RENDER_TIMESTAMP("FellowEngine Strands Bin");
		once(MODE_BIN_CLEAR, grid_tiles * 2, 1, false);
		per_set(MODE_BIN_COUNT, false);
		RENDER_TIMESTAMP("FellowEngine Strands Bin Scan");
		once(MODE_BIN_SCAN, 1, 1, true);
		RENDER_TIMESTAMP("FellowEngine Strands Bin Scatter");
		per_set(MODE_BIN_SCATTER, false);
		RENDER_TIMESTAMP("FellowEngine Strands Tiles");
		once(MODE_TILE, uint32_t(grid.x), uint32_t(grid.y), true);
		// Milestone 289: the dense tiles, a workgroup a chunk of their entries (as many as the scan counted).
		RENDER_TIMESTAMP("FellowEngine Strands Dense Tiles");
		for (const Mode mode : { MODE_TILE_DENSE_DEPTH, MODE_TILE_DENSE_ACCUM }) {
			RD::ComputeListID list = rd->compute_list_begin();
			rd->compute_list_bind_compute_pipeline(list, pipelines[mode]);
			rd->compute_list_bind_uniform_set(list, frame_set(mode), 0);
			uint32_t push[4] = { 0, tile_list_capacity, tile_chunks_capacity - 3, tile_chunk };
			rd->compute_list_set_push_constant(list, push, sizeof(push));
			rd->compute_list_dispatch_indirect(list, tile_chunks, 0);
			rd->compute_list_end();
		}
	} else {
		// Cleared over the rectangle; the segments' nearest depth, then their coverage and light.
		once(MODE_CLEAR, frame_rect.size.x, frame_rect.size.y, false);
		RENDER_TIMESTAMP("FellowEngine Strands Depth");
		per_set(MODE_DEPTH, false);
		RENDER_TIMESTAMP("FellowEngine Strands Accumulate");
		per_set(MODE_ACCUM, false);
	}
	segments_drawn = drawn;
	RENDER_TIMESTAMP("FellowEngine Strands Composite");
	if (p_color_framebuffer.is_valid()) {
		// Milestone 382 (decision 0539): drawn into the colour attachment (the Mobile renderer), the light divided by its
		// luminance multiplier; no motion vectors (that renderer has none).
		RID color_sh = depth_shader.version_get_shader(depth_version, 1);
		if (color_sh.is_valid()) {
			struct {
				int32_t rect[4];
				float projection[4];
				float min_optical_depth;
				float inv_luminance_multiplier;
				float pad[2];
			} pc = {};
			pc.rect[0] = frame_rect.position.x;
			pc.rect[1] = frame_rect.position.y;
			pc.rect[2] = frame_rect.size.x;
			pc.rect[3] = frame_rect.size.y;
			pc.inv_luminance_multiplier = 1.0f / MAX(p_luminance_multiplier, 1e-4f);
			RD::Uniform u_accum(RD::UNIFORM_TYPE_STORAGE_BUFFER, 0, accum);
			RD::DrawListID dl = rd->draw_list_begin(p_color_framebuffer, RD::DRAW_DEFAULT_ALL, Vector<Color>(), 1.0f, 0, Rect2(frame_rect));
			rd->draw_list_bind_render_pipeline(dl, color_blend.get_pipeline(color_sh, p_color_framebuffer, FellowRasterBlend::BLEND_OVER));
			rd->draw_list_bind_uniform_set(dl, UniformSetCacheRD::get_singleton()->get_cache(color_sh, 0, u_accum), 0);
			rd->draw_list_set_push_constant(dl, &pc, sizeof(pc));
			rd->draw_list_draw(dl, false, 1, 3);
			rd->draw_list_end();
		}
	} else {
		RD::ComputeListID list = rd->compute_list_begin();
		rd->compute_list_bind_compute_pipeline(list, pipelines[MODE_COMPOSITE]);
		rd->compute_list_bind_uniform_set(list, frame_set(MODE_COMPOSITE), 0);
		rd->compute_list_dispatch_threads(list, frame_rect.size.x, frame_rect.size.y, 1);
		rd->compute_list_end();
	}
	// Decision 0420: their nearest depth where they cover half the pixel or more (the gas volumes, the transparent pass,
	// TAA's nearest-depth motion and the depth of field then see the hair).
	if (frame.write_depth) {
		RENDER_TIMESTAMP("FellowEngine Strands Depth Write");
		RID fb = FramebufferCacheRD::get_singleton()->get_cache(p_depth);
		RID depth_sh = depth_shader.version_get_shader(depth_version, 0);
		if (fb.is_valid() && depth_sh.is_valid()) {
			struct {
				int32_t rect[4];
				float projection[4];
				float min_optical_depth;
				float pad[3];
			} pc;
			pc.rect[0] = frame_rect.position.x;
			pc.rect[1] = frame_rect.position.y;
			pc.rect[2] = frame_rect.size.x;
			pc.rect[3] = frame_rect.size.y;
			pc.projection[0] = frame.depth_projection.columns[2][2];
			pc.projection[1] = frame.depth_projection.columns[3][2];
			pc.projection[2] = frame.depth_projection.columns[2][3];
			pc.projection[3] = frame.depth_projection.columns[3][3];
			pc.min_optical_depth = -Math::log(1.0f - STRANDS_DEPTH_COVERAGE);
			pc.pad[0] = pc.pad[1] = pc.pad[2] = 0.0f;
			RD::Uniform u_accum(RD::UNIFORM_TYPE_STORAGE_BUFFER, 0, accum);
			RD::DrawListID dl = rd->draw_list_begin(fb, RD::DRAW_DEFAULT_ALL, Vector<Color>(), 0.0f, 0, Rect2(frame_rect));
			rd->draw_list_bind_render_pipeline(dl, depth_pipeline.get_render_pipeline(RD::INVALID_ID, rd->framebuffer_get_format(fb)));
			rd->draw_list_bind_uniform_set(dl, UniformSetCacheRD::get_singleton()->get_cache(depth_sh, 0, u_accum), 0);
			rd->draw_list_set_push_constant(dl, &pc, sizeof(pc));
			rd->draw_list_draw(dl, false, 1, 3);
			rd->draw_list_end();
		}
	}
}

} // namespace RendererRD

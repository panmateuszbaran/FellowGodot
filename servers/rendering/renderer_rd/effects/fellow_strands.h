/**************************************************************************/
/*  fellow_strands.h                                                      */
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

#include "core/math/aabb.h"
#include "core/math/projection.h"
#include "core/math/transform_3d.h"
#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"
#include "core/templates/safe_refcount.h"
#include "servers/rendering/renderer_rd/effects/fellow_raster_blend.h"
#include "servers/rendering/renderer_rd/pipeline_cache_rd.h"
#include "servers/rendering/renderer_rd/shaders/effects/fellow_strands.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/effects/fellow_strands_depth.glsl.gen.h"
#include "servers/rendering/rendering_device.h"

namespace RendererRD {

// FellowEngine strands (docs/decisions/0418-strand-rasterizer.md): FellowHair3D's strands drawn by a compute
// rasterizer — every segment of every strand drawn as a line of its true width, its coverage in each pixel accumulated
// as optical depth and its light averaged with the front strands weighing most, composited over the colour buffer before
// the transparent pass. The scene side (modules/fellow_fluid's FellowHair3D with render_mode STRANDS) calls this on the
// render thread: its strands' guides and weights once, its frame's parameters each frame.
class FellowStrands {
public:
	// fellow_strands.glsl's Set (std140).
	struct SetUBO {
		int32_t info[4]; // guides, points a guide, this frame's first row, strands drawn
		int32_t info2[4]; // segments a strand, flags (1: the deep opacity made for an omni or spot light), the last frame's
		// first row, the positional lights near the hair

		float widths[4]; // root width (m), tip width (m), width scale, frizz's waves a strand (decision 0482)
		float root_color[4]; // linear; a: colour variation
		float tip_color[4]; // linear; a: root occlusion
		float spec[4]; // shift, strength, sharpness, transmission
		float shade[4]; // layer occlusion, self-shadow, clump, frizz (m; decision 0482)
		float self_shadow_dir[4]; // world, towards the light the deep opacity was made for
		int32_t lights[8]; // the positional lights near the hair (decision 0419): their buffers' indices, SPOT_LIGHT for a spot's
		// Decision 0422: a grass set's (blades made from its tufts on the GPU).
		int32_t grass[4]; // 1, blades a tuft, -, -
		float grass_shape[4]; // the blades' height (m at scale 1), a tuft's radius (m at scale 1), their lean (0-1), their bend in the wind
		float grass_wind[4]; // -
		float grass_range[4]; // the camera distance the blades end at (m), the band they fade over (m), time now, last frame's
	};
	static constexpr int32_t SPOT_LIGHT = 0x40000000; // fellow_strands.glsl's POSITIONAL_SPOT
	static constexpr int MAX_SET_LIGHTS = 8;

	struct FrameParams {
		Projection view_projection; // corrected (jittered) projection * view
		Projection projection; // the jittered projection (its scale)
		Projection motion_current; // corrected projection * view without the jitter (the motion vectors')
		Projection motion_previous; // the last frame's
		RID velocity; // the motion vectors' buffer, when there is one
		Projection depth_projection; // decision 0420: the depth buffer's projection (corrected), its z
		float time = 0.0f; // decision 0422: the scene shader's TIME, and the last frame's
		float time_step = 0.0f;
		bool write_depth = false; // decision 0420: the strands' depth into the depth buffer where they cover enough
		// Decision 0421: the environment's fog (RenderSceneDataRD's fields) and the volumetric fog.
		int fog_mode = 0; // 0 none, 1 exponential, 2 depth
		Color fog_light; // linear, × energy
		float fog_density = 0.0f;
		float fog_height = 0.0f;
		float fog_height_density = 0.0f;
		float fog_sun_scatter = 0.0f;
		float fog_aerial_perspective = 0.0f;
		float fog_depth_begin = 0.0f;
		float fog_depth_end = 0.0f;
		float fog_depth_curve = 1.0f;
		float z_near = 0.05f;
		float z_far = 4000.0f;
		RID volumetric_fog; // its 3D texture, when there is one
		// Decision 0424: SDFGI's probes for the ambient light (all three, or none).
		RID sdfgi_ubo;
		RID sdfgi_lightprobes;
		RID sdfgi_occlusion;
		float volumetric_fog_inv_length = 1.0f;
		float volumetric_fog_detail_spread = 1.0f;
		Vector3 camera_position;
		Transform3D view; // world -> view
		uint32_t directional_lights_count = 0; // the scene shader's directional lights (their buffer's)
		bool shadows = false; // their shadow maps drawn
		Color ambient_color; // a: the sky's contribution
		bool use_ambient = false;
		bool use_sky = false;
		float sky_factor = 1.0f;
		Basis sky_xform;
		RID radiance;
		float radiance_border[2] = { 0.0f, 1.0f };
		float radiance_level = 0.0f;
		RID directional_lights;
		RID shadow_atlas;
		RID omni_lights; // decision 0419: the scene shader's omni and spot lights, their shadow atlas
		RID spot_lights;
		RID positional_shadow_atlas;
		RID vsm_pool;
		RID vsm_buffer;
		Size2i size;
		uint32_t frame = 0;
	};

private:
	struct FrameUBO { // fellow_strands.glsl's Frame (std140)
		float view_projection[16];
		float view[16];
		float motion_current[16];
		float motion_previous[16];
		float sky_xform[16];
		float camera_position[4];
		int32_t lights[4];
		float ambient_color[4];
		float sky_params[4];
		float radiance_border[4];
		int32_t sizes[4];
		int32_t rect[4];
		float fog_color[4];
		float fog_height[4];
		float fog_depth[4];
		float volumetric_fog[4];
		float fog_range[4];
	};

	struct Set {
		RID strand_buffer; // two vec4 a strand
		uint32_t strand_capacity = 0;
		uint32_t strands = 0; // built
		RID ubo;
		SetUBO params;
		RID guides; // the guides' texture (the RenderingServer's)
		AABB aabb; // world
		uint32_t layers = 1; // the node's (the lights' cull masks)
		bool grass = false; // decision 0422: a grass set (its tufts in the strand buffer)
		bool visible = false;
		uint64_t frame = 0; // the last frame its parameters came
		int32_t draw_segments = 0; // the segments a strand is drawn with this frame (0: not yet set)
	};

	enum Mode {
		MODE_CLEAR,
		MODE_POINTS, // milestone 288: each strand point placed and lit once
		MODE_POINTS_ARRAY,
		MODE_DEPTH,
		MODE_ACCUM,
		MODE_BIN_CLEAR, // milestone 288: the tiled path
		MODE_BIN_COUNT,
		MODE_BIN_SCAN,
		MODE_BIN_SCATTER,
		MODE_TILE,
		MODE_TILE_DENSE_DEPTH, // milestone 289: a dense tile's chunks
		MODE_TILE_DENSE_ACCUM,
		MODE_COMPOSITE,
		MODE_MAX
	};

	static FellowStrands *singleton;
	static SafeNumeric<uint32_t> next_id;

	FellowStrandsShaderRD shader;
	RID version;
	FellowStrandsDepthShaderRD depth_shader; // decision 0420
	RID depth_version;
	PipelineCacheRD depth_pipeline;
	FellowRasterBlend color_blend; // milestone 382: the composite's pipelines (depth_shader's MODE_COLOR), per format
	RID pipelines[MODE_MAX];
	RID frame_ubo;
	RID accum;
	uint32_t accum_pixels = 0; // its capacity
	RID points; // milestone 288: the frame's strand points (32 bytes each)
	uint32_t points_capacity = 0;
	RID tiles; // milestone 288: the tiled path's tiles (counts, fill, first entries) and entries
	uint32_t tiles_capacity = 0;
	RID tile_list;
	uint32_t tile_list_capacity = 0;
	RID tile_chunks; // milestone 289: the dense tiles' chunks (an indirect dispatch's arguments first)
	uint32_t tile_chunks_capacity = 0;
	uint32_t tile_chunk = 2048; // rendering/fellow/strands/tile_chunk

	RID nearest_sampler;
	RID linear_sampler;
	RID linear_mip_sampler;
	RID linear_repeat_sampler;
	RID vsm_dummy_pool;
	RID vsm_dummy_buffer;
	RID velocity_dummy;
	RID weather_dummy; // decision 0423: a weather block without wind
	RID sdfgi_dummy; // decision 0424: an SDFGI block (unread without SDFGI)
	LocalVector<Vector4> light_spheres[2]; // this frame's omni and spot lights (view space, range)
	LocalVector<uint32_t> light_masks[2];
	HashMap<uint32_t, Set> sets;
	LocalVector<uint32_t> frame_sets;
	Rect2i frame_rect;
	FrameParams frame;
	bool frame_active = false;
	uint64_t frames = 0;
	uint64_t segments_drawn = 0;

	FellowStrands();
	RID _vsm_dummy_pool();
	RID _vsm_dummy_buffer();
	RID _velocity_dummy();

public:
	static FellowStrands *get_singleton(); // created on first use (render thread); nullptr without a RenderingDevice
	static FellowStrands *get_singleton_if_exists() { return singleton; }
	static void finalize();
	static uint32_t allocate_id(); // any thread

	// p_strands: two vec4 a strand (fellow_strands.glsl's Strands).
	void set_strands(uint32_t p_id, const Vector<uint8_t> &p_strands);
	void set_frame(uint32_t p_id, RID p_guides, const SetUBO &p_params, const AABB &p_aabb, bool p_visible, uint32_t p_layers);
	void free_set(uint32_t p_id);
	// Decision 0422: a grass set — two vec4 a tuft (its root and scale, its up and seed, world), its look and shape in
	// p_params (grass[0] 1), its box (world); drawn until freed. The blades sway in FellowEngine's wind (decision 0423).
	void set_grass(uint32_t p_id, const Vector<uint8_t> &p_tufts, const SetUBO &p_params, const AABB &p_aabb, uint32_t p_layers);
	void set_grass_visible(uint32_t p_id, bool p_visible, uint32_t p_layers);
	bool has_sets() const { return !sets.is_empty(); }

	// The frame's sets in view and their screen rectangle; false when none is.
	bool begin_frame(const FrameParams &p_frame);
	// p_color a storage image (Forward+: composited by a compute pass, the motion vectors written), or with
	// p_color_framebuffer (a framebuffer of p_color alone: the Mobile renderer, milestone 382) drawn into it, the light
	// divided by p_luminance_multiplier.
	void render(RID p_color, RID p_depth, RID p_color_framebuffer = RID(), float p_luminance_multiplier = 1.0f);
	uint64_t get_segments_drawn() const { return segments_drawn; }

	~FellowStrands();
};

} // namespace RendererRD

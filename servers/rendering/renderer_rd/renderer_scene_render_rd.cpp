/**************************************************************************/
/*  renderer_scene_render_rd.cpp                                          */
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

#include "renderer_scene_render_rd.h"

#include "core/config/project_settings.h"
#include "core/io/image.h"
#include "servers/rendering/fellow_settings.h"
#include "servers/rendering/fellow_settings_look.h"
#include "servers/rendering/renderer_rd/effects/fellow_gas.h"
#include "servers/rendering/renderer_rd/effects/fellow_gi_cover.h"
#include "servers/rendering/renderer_rd/effects/fellow_rainbow.h"
#include "servers/rendering/renderer_rd/effects/fellow_strands.h"
#include "servers/rendering/renderer_rd/effects/fellow_weather.h"
#include "servers/rendering/renderer_rd/environment/fog.h"
#include "servers/rendering/renderer_rd/framebuffer_cache_rd.h"
#include "servers/rendering/renderer_rd/shaders/decal_data_inc.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/light_data_inc.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/scene_data_inc.glsl.gen.h"
#include "servers/rendering/renderer_rd/storage_rd/particles_storage.h"
#include "servers/rendering/renderer_rd/storage_rd/texture_storage.h"
#include "servers/rendering/rendering_server_default.h"
#include "servers/rendering/rendering_server_enums.h"
#include "servers/rendering/shader_include_db.h"
#include "servers/rendering/storage/camera_attributes_storage.h"

void get_vogel_disk(float *r_kernel, int p_sample_count) {
	const float golden_angle = 2.4;

	for (int i = 0; i < p_sample_count; i++) {
		float r = Math::sqrt(float(i) + 0.5) / Math::sqrt(float(p_sample_count));
		float theta = float(i) * golden_angle;

		r_kernel[i * 4] = Math::cos(theta) * r;
		r_kernel[i * 4 + 1] = Math::sin(theta) * r;
	}
}

RID RendererSceneRenderRD::sky_allocate() {
	return sky.allocate_sky_rid();
}
void RendererSceneRenderRD::sky_initialize(RID p_rid) {
	sky.initialize_sky_rid(p_rid);
}

void RendererSceneRenderRD::sky_set_radiance_size(RID p_sky, int p_radiance_size) {
	sky.sky_set_radiance_size(p_sky, p_radiance_size);
}

void RendererSceneRenderRD::sky_set_mode(RID p_sky, RSE::SkyMode p_mode) {
	sky.sky_set_mode(p_sky, p_mode);
}

void RendererSceneRenderRD::sky_set_material(RID p_sky, RID p_material) {
	sky.sky_set_material(p_sky, p_material);
}

Ref<Image> RendererSceneRenderRD::sky_bake_panorama(RID p_sky, float p_energy, bool p_bake_irradiance, const Size2i &p_size) {
	return sky.sky_bake_panorama(p_sky, p_energy, p_bake_irradiance, p_size);
}

void RendererSceneRenderRD::environment_glow_set_use_bicubic_upscale(bool p_enable) {
	glow_bicubic_upscale = p_enable;
}

void RendererSceneRenderRD::environment_set_volumetric_fog_volume_size(int p_size, int p_depth) {
	volumetric_fog_size = p_size;
	volumetric_fog_depth = p_depth;
}

void RendererSceneRenderRD::environment_set_volumetric_fog_filter_active(bool p_enable) {
	volumetric_fog_filter_active = p_enable;
}

void RendererSceneRenderRD::environment_set_sdfgi_ray_count(RSE::EnvironmentSDFGIRayCount p_ray_count) {
	gi.sdfgi_ray_count = p_ray_count;
}

void RendererSceneRenderRD::environment_set_sdfgi_frames_to_converge(RSE::EnvironmentSDFGIFramesToConverge p_frames) {
	gi.sdfgi_frames_to_converge = p_frames;
}
void RendererSceneRenderRD::environment_set_sdfgi_frames_to_update_light(RSE::EnvironmentSDFGIFramesToUpdateLight p_update) {
	gi.sdfgi_frames_to_update_light = p_update;
}

Ref<Image> RendererSceneRenderRD::environment_bake_panorama(RID p_env, bool p_bake_irradiance, const Size2i &p_size) {
	ERR_FAIL_COND_V(p_env.is_null(), Ref<Image>());

	RSE::EnvironmentBG environment_background = environment_get_background(p_env);

	if (environment_background == RSE::ENV_BG_CAMERA_FEED || environment_background == RSE::ENV_BG_CANVAS || environment_background == RSE::ENV_BG_KEEP) {
		return Ref<Image>(); //nothing to bake
	}

	RSE::EnvironmentAmbientSource ambient_source = environment_get_ambient_source(p_env);

	bool use_ambient_light = false;
	bool use_octmap = false;
	if (ambient_source == RSE::ENV_AMBIENT_SOURCE_BG && (environment_background == RSE::ENV_BG_CLEAR_COLOR || environment_background == RSE::ENV_BG_COLOR)) {
		use_ambient_light = true;
	} else {
		use_octmap = (ambient_source == RSE::ENV_AMBIENT_SOURCE_BG && environment_background == RSE::ENV_BG_SKY) || ambient_source == RSE::ENV_AMBIENT_SOURCE_SKY;
		use_ambient_light = use_octmap || ambient_source == RSE::ENV_AMBIENT_SOURCE_COLOR;
	}
	use_octmap = use_octmap || (environment_background == RSE::ENV_BG_SKY && environment_get_sky(p_env).is_valid());

	Color ambient_color;
	float ambient_color_sky_mix = 0.0;
	if (use_ambient_light) {
		ambient_color_sky_mix = environment_get_ambient_sky_contribution(p_env);
		const float ambient_energy = environment_get_ambient_light_energy(p_env);
		ambient_color = environment_get_ambient_light(p_env);
		ambient_color = ambient_color.srgb_to_linear();
		ambient_color.r *= ambient_energy;
		ambient_color.g *= ambient_energy;
		ambient_color.b *= ambient_energy;
	}

	if (use_octmap) {
		Ref<Image> panorama = sky_bake_panorama(environment_get_sky(p_env), environment_get_bg_energy_multiplier(p_env), p_bake_irradiance, p_size);
		if (use_ambient_light && panorama.is_valid()) {
			for (int x = 0; x < p_size.width; x++) {
				for (int y = 0; y < p_size.height; y++) {
					panorama->set_pixel(x, y, ambient_color.lerp(panorama->get_pixel(x, y), ambient_color_sky_mix));
				}
			}
		}
		return panorama;
	} else {
		const float bg_energy_multiplier = environment_get_bg_energy_multiplier(p_env);
		Color panorama_color = ((environment_background == RSE::ENV_BG_CLEAR_COLOR) ? RSG::texture_storage->get_default_clear_color() : environment_get_bg_color(p_env));
		panorama_color = panorama_color.srgb_to_linear();
		panorama_color.r *= bg_energy_multiplier;
		panorama_color.g *= bg_energy_multiplier;
		panorama_color.b *= bg_energy_multiplier;

		if (use_ambient_light) {
			panorama_color = ambient_color.lerp(panorama_color, ambient_color_sky_mix);
		}

		Ref<Image> panorama = Image::create_empty(p_size.width, p_size.height, false, Image::FORMAT_RGBAF);
		panorama->fill(panorama_color);
		return panorama;
	}
}

/* REFLECTION PROBE */

RID RendererSceneRenderRD::reflection_probe_create_framebuffer(RID p_color, RID p_depth) {
	Vector<RID> fb;
	fb.push_back(p_color);
	fb.push_back(p_depth);
	return RD::get_singleton()->framebuffer_create(fb);
}

/* FOG VOLUME INSTANCE */

RID RendererSceneRenderRD::fog_volume_instance_create(RID p_fog_volume) {
	return RendererRD::Fog::get_singleton()->fog_volume_instance_create(p_fog_volume);
}

void RendererSceneRenderRD::fog_volume_instance_set_transform(RID p_fog_volume_instance, const Transform3D &p_transform) {
	RendererRD::Fog::get_singleton()->fog_volume_instance_set_transform(p_fog_volume_instance, p_transform);
}

void RendererSceneRenderRD::fog_volume_instance_set_active(RID p_fog_volume_instance, bool p_active) {
	RendererRD::Fog::get_singleton()->fog_volume_instance_set_active(p_fog_volume_instance, p_active);
}

RID RendererSceneRenderRD::fog_volume_instance_get_volume(RID p_fog_volume_instance) const {
	return RendererRD::Fog::get_singleton()->fog_volume_instance_get_volume(p_fog_volume_instance);
}

Vector3 RendererSceneRenderRD::fog_volume_instance_get_position(RID p_fog_volume_instance) const {
	return RendererRD::Fog::get_singleton()->fog_volume_instance_get_position(p_fog_volume_instance);
}

/* VOXEL GI */

RID RendererSceneRenderRD::voxel_gi_instance_create(RID p_base) {
	return gi.voxel_gi_instance_create(p_base);
}

void RendererSceneRenderRD::voxel_gi_instance_set_transform_to_data(RID p_probe, const Transform3D &p_xform) {
	if (!is_dynamic_gi_supported()) {
		return;
	}

	gi.voxel_gi_instance_set_transform_to_data(p_probe, p_xform);
}

bool RendererSceneRenderRD::voxel_gi_needs_update(RID p_probe) const {
	if (!is_dynamic_gi_supported()) {
		return false;
	}

	return gi.voxel_gi_needs_update(p_probe);
}

void RendererSceneRenderRD::voxel_gi_update(RID p_probe, bool p_update_light_instances, const Vector<RID> &p_light_instances, const PagedArray<RenderGeometryInstance *> &p_dynamic_objects) {
	if (!is_dynamic_gi_supported()) {
		return;
	}

	gi.voxel_gi_update(p_probe, p_update_light_instances, p_light_instances, p_dynamic_objects);
}

void RendererSceneRenderRD::_debug_sdfgi_probes(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_framebuffer, const uint32_t p_view_count, const Projection *p_camera_with_transforms) {
	ERR_FAIL_COND(p_render_buffers.is_null());

	if (!p_render_buffers->has_custom_data(RB_SCOPE_SDFGI)) {
		return; //nothing to debug
	}

	Ref<RendererRD::GI::SDFGI> sdfgi = p_render_buffers->get_custom_data(RB_SCOPE_SDFGI);

	sdfgi->debug_probes(p_framebuffer, p_view_count, p_camera_with_transforms);
}

////////////////////////////////
Ref<RenderSceneBuffers> RendererSceneRenderRD::render_buffers_create() {
	Ref<RenderSceneBuffersRD> rb;
	rb.instantiate();

	rb->set_can_be_storage(_render_buffers_can_be_storage());
	rb->set_max_cluster_elements(max_cluster_elements);
	rb->set_preferred_data_format(_render_buffers_get_preferred_color_format());
	if (vrs) {
		rb->set_vrs(vrs);
	}

	setup_render_buffer_data(rb);

	return rb;
}

bool RendererSceneRenderRD::_compositor_effects_has_flag(const RenderDataRD *p_render_data, RSE::CompositorEffectFlags p_flag, RSE::CompositorEffectCallbackType p_callback_type) {
	RendererCompositorStorage *comp_storage = RendererCompositorStorage::get_singleton();

	if (p_render_data->compositor.is_null()) {
		return false;
	}

	if (p_render_data->reflection_probe.is_valid()) {
		return false;
	}

	ERR_FAIL_COND_V(!comp_storage->is_compositor(p_render_data->compositor), false);
	Vector<RID> re_rids = comp_storage->compositor_get_compositor_effects(p_render_data->compositor, p_callback_type, true);

	for (RID rid : re_rids) {
		if (comp_storage->compositor_effect_get_flag(rid, p_flag)) {
			return true;
		}
	}

	return false;
}

bool RendererSceneRenderRD::_has_compositor_effect(RSE::CompositorEffectCallbackType p_callback_type, const RenderDataRD *p_render_data) {
	RendererCompositorStorage *comp_storage = RendererCompositorStorage::get_singleton();

	if (p_render_data->compositor.is_null()) {
		return false;
	}

	if (p_render_data->reflection_probe.is_valid()) {
		return false;
	}

	ERR_FAIL_COND_V(!comp_storage->is_compositor(p_render_data->compositor), false);

	Vector<RID> effects = comp_storage->compositor_get_compositor_effects(p_render_data->compositor, p_callback_type, true);

	return effects.size() > 0;
}

void RendererSceneRenderRD::_process_compositor_effects(RSE::CompositorEffectCallbackType p_callback_type, const RenderDataRD *p_render_data) {
	RendererCompositorStorage *comp_storage = RendererCompositorStorage::get_singleton();

	if (p_render_data->compositor.is_null()) {
		return;
	}

	if (p_render_data->reflection_probe.is_valid()) {
		return;
	}

	ERR_FAIL_COND(!comp_storage->is_compositor(p_render_data->compositor));

	Vector<RID> re_rids = comp_storage->compositor_get_compositor_effects(p_render_data->compositor, p_callback_type, true);

	for (RID rid : re_rids) {
		Callable callback = comp_storage->compositor_effect_get_callback(rid);
		Array arr = { p_callback_type, p_render_data };
		callback.callv(arr);
	}
}

void RendererSceneRenderRD::_render_buffers_ensure_screen_texture(const RenderDataRD *p_render_data) {
	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	if (!rb->has_internal_texture()) {
		// We're likely rendering reflection probes where we can't use our backbuffers.
		return;
	}

	bool can_use_storage = _render_buffers_can_be_storage();
	Size2i size = rb->get_internal_size();

	// When upscaling, the blur texture needs to be at the target size for post-processing to work. We prefer to use a
	// dedicated backbuffer copy texture instead if the blur texture is not an option so shader effects work correctly.
	Size2i target_size = rb->get_target_size();
	bool internal_size_matches = (size.width == target_size.width) && (size.height == target_size.height);
	bool reuse_blur_texture = !rb->has_upscaled_texture() || internal_size_matches;
	if (reuse_blur_texture) {
		rb->allocate_blur_textures();
	} else {
		if (!rb->has_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_COLOR)) {
			uint32_t usage_bits = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_CAN_COPY_TO_BIT;
			usage_bits |= can_use_storage ? RD::TEXTURE_USAGE_STORAGE_BIT : RD::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
			// This needs to have mipmaps if any shader needs textureLod to work on screen_texture
			uint32_t mipmaps_required = Image::get_image_required_mipmaps(size.x, size.y, Image::FORMAT_RGBAH);
			rb->create_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_COLOR, rb->get_base_data_format(), usage_bits, RenderingDeviceCommons::TEXTURE_SAMPLES_1, { 0, 0 }, 0U, mipmaps_required);
		}
	}
}

void RendererSceneRenderRD::_render_buffers_copy_screen_texture(const RenderDataRD *p_render_data) {
	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	if (!rb->has_internal_texture()) {
		// We're likely rendering reflection probes where we can't use our backbuffers.
		return;
	}

	RD::get_singleton()->draw_command_begin_label("Copy Screen Texture");

	StringName texture_name;
	bool can_use_storage = _render_buffers_can_be_storage();
	Size2i size = rb->get_internal_size();

	// When upscaling, the blur texture needs to be at the target size for post-processing to work. We prefer to use a
	// dedicated backbuffer copy texture instead if the blur texture is not an option so shader effects work correctly.
	Size2i target_size = rb->get_target_size();
	bool internal_size_matches = (size.width == target_size.width) && (size.height == target_size.height);
	bool reuse_blur_texture = !rb->has_upscaled_texture() || internal_size_matches;
	if (reuse_blur_texture) {
		texture_name = RB_TEX_BLUR_0;
	} else {
		texture_name = RB_TEX_BACK_COLOR;
	}

	for (uint32_t v = 0; v < rb->get_view_count(); v++) {
		RID texture = rb->get_internal_texture(v);
		int mipmaps = fellow_screen_copy_mipmaps ? int(rb->get_texture_format(RB_SCOPE_BUFFERS, texture_name).mipmaps) : 1;
		RID dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, texture_name, v, 0);

		if (can_use_storage) {
			copy_effects->copy_to_rect(texture, dest, Rect2i(0, 0, size.x, size.y));
		} else {
			RID fb = FramebufferCacheRD::get_singleton()->get_cache(dest);
			copy_effects->copy_to_fb_rect(texture, fb, Rect2i(0, 0, size.x, size.y));
		}

		for (int i = 1; i < mipmaps; i++) {
			RID source = dest;
			dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, texture_name, v, i);
			Size2i msize = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, texture_name, i);

			if (can_use_storage) {
				copy_effects->make_mipmap(source, dest, msize);
			} else {
				copy_effects->make_mipmap_raster(source, dest, msize);
			}
		}
	}

	RD::get_singleton()->draw_command_end_label();
}

void RendererSceneRenderRD::_render_buffers_ensure_depth_texture(const RenderDataRD *p_render_data) {
	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	if (!rb->has_depth_texture()) {
		// We're likely rendering reflection probes where we can't use our backbuffers.
		return;
	}

	// Note, this only creates our back depth texture if we haven't already created it.
	uint32_t usage_bits = RD::TEXTURE_USAGE_SAMPLING_BIT;
	usage_bits |= RD::TEXTURE_USAGE_CAN_COPY_TO_BIT | RD::TEXTURE_USAGE_STORAGE_BIT;
	usage_bits |= RD::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT; // Set this as color attachment because we're copying data into it, it's not actually used as a depth buffer

	rb->create_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH, RD::DATA_FORMAT_R32_SFLOAT, usage_bits, RD::TEXTURE_SAMPLES_1);
}

void RendererSceneRenderRD::_render_buffers_copy_depth_texture(const RenderDataRD *p_render_data, bool p_use_msaa) {
	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	if (!rb->has_depth_texture()) {
		// We're likely rendering reflection probes where we can't use our backbuffers.
		return;
	}

	RD::get_singleton()->draw_command_begin_label("Copy Depth Texture");

	bool can_use_storage = _render_buffers_can_be_storage();
	Size2i size = rb->get_internal_size();
	for (uint32_t v = 0; v < p_render_data->scene_data->view_count; v++) {
		RID depth_texture = rb->get_depth_texture(v);
		RID depth_back_texture = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH, v, 0);

		if (can_use_storage) {
			copy_effects->copy_to_rect(depth_texture, depth_back_texture, Rect2i(0, 0, size.x, size.y));
		} else {
			RID depth_back_fb = FramebufferCacheRD::get_singleton()->get_cache(depth_back_texture);
			if (p_use_msaa) {
				static const int texture_multisamples[RSE::VIEWPORT_MSAA_MAX] = { 1, 2, 4, 8 };

				resolve_effects->resolve_depth_raster(rb->get_depth_msaa(v), depth_back_fb, texture_multisamples[rb->get_msaa_3d()]);
			} else {
				copy_effects->copy_to_fb_rect(depth_texture, depth_back_fb, Rect2i(0, 0, size.x, size.y));
			}
		}
	}

	RD::get_singleton()->draw_command_end_label();
}

// FellowEngine white balance (decision 0114, after Unreal's): the scene's white — CIE daylight at `p_temperature`
// kelvin (the Planckian locus below 4000 K), moved along the isotherm by `p_tint` (positive: greener, so the image turns
// magenta) — adapted to D65 by the Bradford transform; the matrix in linear sRGB, columns.
static void _fellow_white_balance_matrix(float p_temperature, float p_tint, float *r_m) {
	const double T = CLAMP(double(p_temperature), 1000.0, 25000.0);
	// Krystek's Planckian locus in CIE 1960 uv.
	auto planck_uv = [](double t, double &u, double &v) {
		u = (0.860117757 + 1.54118254e-4 * t + 1.28641212e-7 * t * t) / (1.0 + 8.42420235e-4 * t + 7.08145163e-7 * t * t);
		v = (0.317398726 + 4.22806245e-5 * t + 4.20481691e-8 * t * t) / (1.0 - 2.89741816e-5 * t + 1.61456053e-7 * t * t);
	};
	double x, y;
	if (T < 4000.0) {
		double u, v;
		planck_uv(T, u, v);
		x = 3.0 * u / (2.0 * u - 8.0 * v + 4.0);
		y = 2.0 * v / (2.0 * u - 8.0 * v + 4.0);
	} else {
		// CIE daylight; 6500 K taken as D65 (6504 K with today's radiation constant).
		const double t = T * (6504.0 / 6500.0);
		const double t3 = t * t * t;
		x = t <= 7000.0 ? (-4.6070e9 / t3 + 2.9678e6 / (t * t) + 0.09911e3 / t + 0.244063) : (-2.0064e9 / t3 + 1.9018e6 / (t * t) + 0.24748e3 / t + 0.237040);
		y = -3.0 * x * x + 2.87 * x - 0.275;
	}
	if (p_tint != 0.0f) {
		// Along the isotherm (perpendicular to the locus in uv), towards green (+v) for a positive tint.
		double u0, v0, u1, v1;
		planck_uv(T - 1.0, u0, v0);
		planck_uv(T + 1.0, u1, v1);
		double nu = -(v1 - v0);
		double nv = u1 - u0;
		const double len = Math::sqrt(nu * nu + nv * nv);
		nu /= len;
		nv /= len;
		if (nv < 0.0) {
			nu = -nu;
			nv = -nv;
		}
		double u = 4.0 * x / (-2.0 * x + 12.0 * y + 3.0);
		double v = 6.0 * y / (-2.0 * x + 12.0 * y + 3.0);
		u += nu * double(p_tint) * 0.05;
		v += nv * double(p_tint) * 0.05;
		x = 3.0 * u / (2.0 * u - 8.0 * v + 4.0);
		y = 2.0 * v / (2.0 * u - 8.0 * v + 4.0);
	}
	const Basis to_xyz(0.4124564, 0.3575761, 0.1804375, 0.2126729, 0.7151522, 0.0721750, 0.0193339, 0.1191920, 0.9503041);
	const Basis bradford(0.8951, 0.2664, -0.1614, -0.7502, 1.7135, 0.0367, 0.0389, -0.0685, 1.0296);
	const Vector3 src_xyz(x / y, 1.0, (1.0 - x - y) / y);
	const Vector3 dst_xyz(0.31271 / 0.32902, 1.0, (1.0 - 0.31271 - 0.32902) / 0.32902);
	const Vector3 src_lms = bradford.xform(src_xyz);
	const Vector3 dst_lms = bradford.xform(dst_xyz);
	const Basis scale(dst_lms.x / src_lms.x, 0, 0, 0, dst_lms.y / src_lms.y, 0, 0, 0, dst_lms.z / src_lms.z);
	const Basis m = to_xyz.inverse() * bradford.inverse() * scale * bradford * to_xyz;
	for (int c = 0; c < 3; c++) {
		for (int r = 0; r < 3; r++) {
			r_m[c * 3 + r] = float(m.rows[r][c]);
		}
	}
}

void RendererSceneRenderRD::_render_buffers_post_process_and_tonemap(const RenderDataRD *p_render_data, bool p_use_msaa) {
	RendererRD::TextureStorage *texture_storage = RendererRD::TextureStorage::get_singleton();

	ERR_FAIL_NULL(p_render_data);

	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	ERR_FAIL_COND_MSG(p_render_data->reflection_probe.is_valid(), "Post processes should not be applied on reflection probes.");

	// Glow, auto exposure and DoF (if enabled).

	Size2i target_size = rb->get_target_size();
	bool can_use_effects = target_size.x >= 8 && target_size.y >= 8; // FIXME I think this should check internal size, we do all our post processing at this size...
	can_use_effects &= _debug_draw_can_use_effects(debug_draw);
	bool can_use_storage = _render_buffers_can_be_storage();

	RSE::ViewportScaling3DMode scale_mode = rb->get_scaling_3d_mode();
	bool use_upscaled_texture = rb->has_upscaled_texture() && (scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_FSR2 || scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_METALFX_TEMPORAL);
	SpatialUpscaler *spatial_upscaler = nullptr;
	if (can_use_effects) {
		if (scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_FSR) {
			spatial_upscaler = fsr;
		} else if (scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_METALFX_SPATIAL) {
#if METAL_ENABLED
			spatial_upscaler = mfx_spatial;
#endif
		}
	}

	bool use_fxaa = rb->get_screen_space_aa() == RSE::VIEWPORT_SCREEN_SPACE_AA_FXAA;
	bool use_smaa = smaa && rb->get_screen_space_aa() == RSE::VIEWPORT_SCREEN_SPACE_AA_SMAA;
	// If doing bilinear or nearest scaling + FXAA / SMAA, the framebuffer must be scaled in a framebuffer copy after AA is applied.
	bool using_scaling_pass = spatial_upscaler || ((use_fxaa || use_smaa) && (scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_BILINEAR || scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_NEAREST));

	RID render_target = rb->get_render_target();
	RID color_texture = use_upscaled_texture ? rb->get_upscaled_texture() : rb->get_internal_texture();
	Size2i color_size = use_upscaled_texture ? target_size : rb->get_internal_size();

	// FellowEngine postfx/taa_direct_output: this frame's TAA output is in its history texture (not copied into the
	// internal texture); the chain reads it there. Where it cannot (depth of field modifies its source in place, more
	// than one view, an upscaler's output), the copy the TAA skipped is made here.
	RID fellow_post_source;
	if (rb->fellow_post_source.is_valid() && rb->fellow_post_source_frame == RSG::rasterizer->get_frame_number()) {
		fellow_post_source = rb->fellow_post_source;
		const bool fellow_dof = RSG::camera_attributes->camera_attributes_uses_dof(p_render_data->camera_attributes) && !p_render_data->transparent_bg;
		if (fellow_dof || rb->get_view_count() != 1 || use_upscaled_texture) {
			copy_effects->copy_to_rect(fellow_post_source, rb->get_internal_texture(0), Rect2i(Point2i(), rb->get_internal_size()));
			fellow_post_source = RID();
		} else {
			color_texture = fellow_post_source;
			Fellow::stats().postfx_taa_direct_frames.increment();
		}
		rb->fellow_post_source = RID();
	}

	bool dest_is_msaa_2d = rb->get_view_count() == 1 && texture_storage->render_target_get_msaa(render_target) != RSE::VIEWPORT_MSAA_DISABLED;

	bool using_dof = RSG::camera_attributes->camera_attributes_uses_dof(p_render_data->camera_attributes);

	if (using_dof && p_render_data->transparent_bg) {
		WARN_PRINT_ONCE("Depth of field is not supported in viewports with a transparent background. Disabling DoF in transparent viewport.");
		using_dof = false;
	}

	if (can_use_effects && using_dof) {
		RENDER_TIMESTAMP("Depth of Field");
		RD::get_singleton()->draw_command_begin_label("DOF");

		rb->allocate_blur_textures();

		RendererRD::BokehDOF::BokehBuffers buffers;

		// Textures we use
		buffers.base_texture_size = color_size;
		buffers.secondary_texture = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, 0, 0);
		buffers.half_texture[0] = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, 0, 0);
		buffers.half_texture[1] = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, 0, 1);

		if (can_use_storage) {
			for (uint32_t i = 0; i < rb->get_view_count(); i++) {
				buffers.base_texture = use_upscaled_texture ? rb->get_upscaled_texture(i) : rb->get_internal_texture(i);
				buffers.depth_texture = rb->get_depth_texture(i);

				// In stereo p_render_data->z_near and p_render_data->z_far can be offset for our combined frustum.
				float z_near = p_render_data->scene_data->view_projection[i].get_z_near();
				float z_far = p_render_data->scene_data->view_projection[i].get_z_far();
				bokeh_dof->bokeh_dof_compute(buffers, p_render_data->camera_attributes, z_near, z_far, p_render_data->scene_data->cam_orthogonal);
			};
		} else {
			// Set framebuffers.
			buffers.secondary_fb = rb->weight_buffers[1].fb;
			buffers.half_fb[0] = rb->weight_buffers[2].fb;
			buffers.half_fb[1] = rb->weight_buffers[3].fb;
			buffers.weight_texture[0] = rb->weight_buffers[0].weight;
			buffers.weight_texture[1] = rb->weight_buffers[1].weight;
			buffers.weight_texture[2] = rb->weight_buffers[2].weight;
			buffers.weight_texture[3] = rb->weight_buffers[3].weight;

			// Set weight buffers.
			buffers.base_weight_fb = rb->weight_buffers[0].fb;

			for (uint32_t i = 0; i < rb->get_view_count(); i++) {
				buffers.base_texture = use_upscaled_texture ? rb->get_upscaled_texture(i) : rb->get_internal_texture(i);
				buffers.depth_texture = p_use_msaa ? rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH, i, 0) : rb->get_depth_texture(i);
				buffers.base_fb = FramebufferCacheRD::get_singleton()->get_cache(buffers.base_texture); // TODO move this into bokeh_dof_raster, we can do this internally

				// In stereo p_render_data->z_near and p_render_data->z_far can be offset for our combined frustum.
				float z_near = p_render_data->scene_data->view_projection[i].get_z_near();
				float z_far = p_render_data->scene_data->view_projection[i].get_z_far();
				bokeh_dof->bokeh_dof_raster(buffers, p_render_data->camera_attributes, z_near, z_far, p_render_data->scene_data->cam_orthogonal);
			}
		}
		RD::get_singleton()->draw_command_end_label();
	}

	// FellowEngine motion blur (post/motion_blur, decision 0078): after TAA and depth of field, on the HDR image, from
	// the velocity buffer; what follows (auto exposure, glow, tone mapping) reads its output.
	if (can_use_effects && can_use_storage && Fellow::motion_blur_enabled() && rb->get_view_count() == 1 && !use_upscaled_texture && rb->has_velocity_buffer(false)) {
		RENDER_TIMESTAMP("FellowEngine Motion Blur");
		const Size2i mb_size = rb->get_internal_size();
		const Size2i mb_tiles((mb_size.x + RendererRD::FellowMotionBlur::TILE_SIZE - 1) / RendererRD::FellowMotionBlur::TILE_SIZE, (mb_size.y + RendererRD::FellowMotionBlur::TILE_SIZE - 1) / RendererRD::FellowMotionBlur::TILE_SIZE);
		const StringName mb_scope = SNAME("fellow_motion_blur");
		if (rb->has_texture(mb_scope, SNAME("tile_max")) && rb->get_texture_format(mb_scope, SNAME("tile_max")).width != uint32_t(mb_tiles.x)) {
			rb->clear_context(mb_scope);
		}
		if (!rb->has_texture(mb_scope, SNAME("color"))) {
			rb->create_texture(mb_scope, SNAME("color"), rb->get_base_data_format(), RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_CAN_COPY_FROM_BIT, RD::TEXTURE_SAMPLES_1, mb_size);
			rb->create_texture(mb_scope, SNAME("tile_max"), RD::DATA_FORMAT_R16G16_SFLOAT, RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT, RD::TEXTURE_SAMPLES_1, mb_tiles);
			rb->create_texture(mb_scope, SNAME("neighbor_max"), RD::DATA_FORMAT_R16G16_SFLOAT, RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT, RD::TEXTURE_SAMPLES_1, mb_tiles);
		}
		if (!fellow_motion_blur) {
			fellow_motion_blur = memnew(RendererRD::FellowMotionBlur);
		}
		RendererRD::FellowMotionBlur::Params mb;
		mb.source = fellow_post_source.is_valid() ? fellow_post_source : rb->get_internal_texture(0);
		mb.depth = rb->get_depth_texture(0);
		mb.velocity = rb->get_velocity_buffer(false, 0);
		mb.tile_max = rb->get_texture(mb_scope, SNAME("tile_max"));
		mb.neighbor_max = rb->get_texture(mb_scope, SNAME("neighbor_max"));
		mb.dest = rb->get_texture(mb_scope, SNAME("color"));
		mb.size = mb_size;
		mb.amount = Fellow::motion_blur_amount();
		mb.sample_count = Fellow::motion_blur_samples();
		mb.max_radius = Fellow::motion_blur_max_radius();
		mb.z_near = p_render_data->scene_data->z_near;
		mb.z_far = p_render_data->scene_data->z_far;
		mb.orthogonal = p_render_data->scene_data->cam_orthogonal;
		{
			// The background's motion: the camera's alone (as MotionVectorsStore reprojects static surfaces, unjittered).
			Projection correction;
			correction.set_depth_correction(true, true, false);
			const RenderSceneDataRD *sd = p_render_data->scene_data;
			mb.sky_reprojection = (correction * sd->prev_cam_projection) * Projection(sd->prev_cam_transform.affine_inverse() * sd->cam_transform) * (correction * sd->cam_projection).inverse();
		}
		fellow_motion_blur->process(mb);
		fellow_post_source = mb.dest;
		color_texture = mb.dest;
	}

	float auto_exposure_scale = 1.0;

	// FellowEngine exposure (post/exposure/histogram, decision 0105; post/local_exposure/*, decision 0106). The histogram
	// writes stock's luminance buffers (storage only where the colour buffer can be); local exposure reads the colour
	// buffer and writes textures of its own: the Mobile renderer's too (milestone 379).
	const bool fellow_exposure_ok = can_use_effects && can_use_storage && Fellow::enabled() && rb->get_view_count() == 1 && !use_upscaled_texture;
	const bool fellow_local_exposure = can_use_effects && Fellow::enabled() && rb->get_view_count() == 1 && !use_upscaled_texture && Fellow::local_exposure_enabled();
	bool fellow_local_done = false;
	// The Mobile renderer's auto exposure from the histogram (post/exposure/mobile, milestone 380): stock's luminance
	// buffers are render targets there, so the histogram adapts a 1 x 1 texture of its own, which the tone mapper reads.
	const bool fellow_mobile_histogram = can_use_effects && !can_use_storage && Fellow::exposure_mobile() && Fellow::exposure_histogram() && rb->get_view_count() == 1 && !use_upscaled_texture;
	RID fellow_mobile_exposure;

	if (can_use_effects && RSG::camera_attributes->camera_attributes_uses_auto_exposure(p_render_data->camera_attributes)) {
		RENDER_TIMESTAMP("Auto exposure");

		RD::get_singleton()->draw_command_begin_label("Auto Exposure");

		Ref<RendererRD::Luminance::LuminanceBuffers> luminance_buffers = luminance->get_luminance_buffers(rb);

		uint64_t auto_exposure_version = RSG::camera_attributes->camera_attributes_get_auto_exposure_version(p_render_data->camera_attributes);
		bool set_immediate = auto_exposure_version != rb->get_auto_exposure_version();
		rb->set_auto_exposure_version(auto_exposure_version);

		double step = RSG::camera_attributes->camera_attributes_get_auto_exposure_adjust_speed(p_render_data->camera_attributes) * time_step;
		float auto_exposure_min_sensitivity = RSG::camera_attributes->camera_attributes_get_auto_exposure_min_sensitivity(p_render_data->camera_attributes);
		float auto_exposure_max_sensitivity = RSG::camera_attributes->camera_attributes_get_auto_exposure_max_sensitivity(p_render_data->camera_attributes);
		if ((fellow_exposure_ok && Fellow::exposure_histogram()) || fellow_mobile_histogram) {
			// The average luminance from a histogram between two percentiles, adapted with Unreal's speeds (decision 0105);
			// written where stock's reduction writes it. Local exposure's grid is built in the same pass over the image.
			if (!fellow_exposure) {
				fellow_exposure = memnew(RendererRD::FellowExposure);
			}
			if (fellow_mobile_histogram) {
				const StringName scope = SNAME("fellow_exposure");
				if (!rb->has_texture(scope, SNAME("current"))) {
					rb->create_texture(scope, SNAME("current"), RD::DATA_FORMAT_R32_SFLOAT, RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_CAN_COPY_TO_BIT, RD::TEXTURE_SAMPLES_1, Size2i(1, 1));
					RD::get_singleton()->texture_clear(rb->get_texture(scope, SNAME("current")), Color(0, 0, 0, 0), 0, 1, 0, 1); // 0: adapt at once
				}
				fellow_mobile_exposure = rb->get_texture(scope, SNAME("current"));
			}
			RendererRD::FellowExposure::Params ep;
			ep.source = fellow_post_source.is_valid() ? fellow_post_source : rb->get_internal_texture();
			ep.size = rb->get_internal_size();
			ep.luminance_multiplier = rb->get_luminance_multiplier();
			ep.histogram = true;
			ep.current = fellow_mobile_histogram ? fellow_mobile_exposure : luminance_buffers->current;
			ep.low_percent = Fellow::exposure_low_percent() * 0.01f;
			ep.high_percent = Fellow::exposure_high_percent() * 0.01f;
			ep.speed_up = Fellow::exposure_speed_up();
			ep.speed_down = Fellow::exposure_speed_down();
			ep.dt = float(time_step);
			ep.immediate = set_immediate;
			ep.min_luminance = auto_exposure_min_sensitivity;
			ep.max_luminance = auto_exposure_max_sensitivity;
			ep.local = fellow_local_exposure;
			ep.blur_size = Fellow::local_exposure_blur_size();
			fellow_exposure->process(ep);
			fellow_local_done = fellow_local_exposure;
		} else {
			luminance->luminance_reduction(fellow_post_source.is_valid() ? fellow_post_source : rb->get_internal_texture(), rb->get_internal_size(), luminance_buffers, auto_exposure_min_sensitivity, auto_exposure_max_sensitivity, step, set_immediate);
		}

		// Swap final reduce with prev luminance.

		auto_exposure_scale = RSG::camera_attributes->camera_attributes_get_auto_exposure_scale(p_render_data->camera_attributes);

		RenderingServerDefault::redraw_request(); // Redraw all the time if auto exposure rendering is on.
		RD::get_singleton()->draw_command_end_label();
	}

	if (fellow_local_exposure && !fellow_local_done) {
		// Local exposure without the histogram (decision 0106).
		RENDER_TIMESTAMP("FellowEngine Local Exposure");
		if (!fellow_exposure) {
			fellow_exposure = memnew(RendererRD::FellowExposure);
		}
		RendererRD::FellowExposure::Params ep;
		ep.source = fellow_post_source.is_valid() ? fellow_post_source : rb->get_internal_texture();
		ep.size = rb->get_internal_size();
		ep.luminance_multiplier = rb->get_luminance_multiplier();
		ep.local = true;
		ep.blur_size = Fellow::local_exposure_blur_size();
		fellow_exposure->process(ep);
		fellow_local_done = true;
	}

	// FellowEngine bloom and lens flare (post/bloom/*, decisions 0112, 0113): from the colour the tone mapper reads (read
	// only, into textures of their own: the Mobile renderer's too, milestone 379).
	bool fellow_bloom_done = false;
	float fellow_shafts_intensity = 0.0f;
	Vector2 fellow_sun_uv;
	if (can_use_effects && Fellow::enabled() && rb->get_view_count() == 1 && Fellow::light_shafts_intensity() > 0.0f) {
		// Light shafts (decision 0116): the first directional light on the screen, faded out as it leaves the view.
		RendererRD::LightStorage *light_storage = RendererRD::LightStorage::get_singleton();
		for (uint32_t i = 0; i < (uint32_t)p_render_data->lights->size(); i++) {
			RID li = (*p_render_data->lights)[i];
			RID base = light_storage->light_instance_get_base_light(li);
			if (light_storage->light_get_type(base) != RSE::LIGHT_DIRECTIONAL || light_storage->light_directional_get_sky_mode(base) == RSE::LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_ONLY) {
				continue;
			}
			const Vector3 to_sun = light_storage->light_instance_get_base_transform(li).basis.get_column(Vector3::AXIS_Z).normalized();
			const Transform3D &cam = p_render_data->scene_data->cam_transform;
			const float facing = (-cam.basis.get_column(Vector3::AXIS_Z)).normalized().dot(to_sun);
			if (facing > 0.0f) {
				const Vector3 view_dir = cam.basis.xform_inv(to_sun);
				const Plane clip = p_render_data->scene_data->cam_projection.xform4(Plane(view_dir.x, view_dir.y, view_dir.z, 0.0f));
				if (clip.d > 1e-6f) {
					fellow_sun_uv = Vector2(clip.normal.x / clip.d * 0.5f + 0.5f, 0.5f - clip.normal.y / clip.d * 0.5f);
					// Fading as the sun leaves the screen (half a screen beyond its edge) and turns away.
					const float out = MAX(MAX(-fellow_sun_uv.x, fellow_sun_uv.x - 1.0f), MAX(-fellow_sun_uv.y, fellow_sun_uv.y - 1.0f));
					const float fade = CLAMP(1.0f - out * 2.0f, 0.0f, 1.0f) * CLAMP(facing * 4.0f, 0.0f, 1.0f);
					fellow_shafts_intensity = Fellow::light_shafts_intensity() * fade;
				}
			}
			break;
		}
	}
	if (can_use_effects && Fellow::enabled() && (Fellow::bloom_enabled() || fellow_shafts_intensity > 0.0f) && rb->get_view_count() == 1) {
		RENDER_TIMESTAMP("FellowEngine Bloom");
		if (!fellow_bloom) {
			fellow_bloom = memnew(RendererRD::FellowBloom);
		}
		RendererRD::FellowBloom::Params bp;
		bp.source = fellow_post_source.is_valid() ? fellow_post_source : rb->get_internal_texture();
		bp.size = rb->get_internal_size();
		bp.scatter = Fellow::bloom_scatter();
		bp.flare_intensity = Fellow::lens_flare_intensity();
		// The thresholds in the colour buffer's units (the Mobile renderer's stores the scene divided by its luminance
		// multiplier, milestone 379; 1 on Forward+).
		bp.flare_threshold = Fellow::lens_flare_threshold() / rb->get_luminance_multiplier();
		bp.shafts_intensity = fellow_shafts_intensity;
		bp.shafts_threshold = Fellow::light_shafts_threshold() / rb->get_luminance_multiplier();
		bp.shafts_length = Fellow::light_shafts_length();
		bp.sun_uv = fellow_sun_uv;
		bp.depth = rb->get_depth_texture();
		fellow_bloom->process(bp);
		fellow_bloom_done = true;
	}

	if (can_use_effects && p_render_data->environment.is_valid() && environment_get_glow_enabled(p_render_data->environment)) {
		RENDER_TIMESTAMP("Glow");

		rb->allocate_blur_textures();

		int mipmaps = int(rb->get_texture_format(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1).mipmaps);
		Vector<float> glow_levels = environment_get_glow_levels(p_render_data->environment);
		bool use_debanding = rb->get_use_debanding() && !texture_storage->render_target_is_using_hdr(render_target);

		int max_glow_index = -1;
		int min_glow_level = RSE::MAX_GLOW_LEVELS;
		for (int i = 0; i < RSE::MAX_GLOW_LEVELS; i++) {
			if (glow_levels[i] > 0.01) {
				max_glow_index = MAX(max_glow_index, i);
				min_glow_level = MIN(min_glow_level, i);
			}
		}

		max_glow_index = MIN(max_glow_index, mipmaps - 1);

		float luminance_multiplier = rb->get_luminance_multiplier();
		if (can_use_storage) {
			RD::get_singleton()->draw_command_begin_label("Gaussian Glow");
			RID luminance_texture;
			if (RSG::camera_attributes->camera_attributes_uses_auto_exposure(p_render_data->camera_attributes)) {
				luminance_texture = luminance->get_current_luminance_buffer(rb); // this will return and empty RID if we don't have an auto exposure buffer
			}
			for (uint32_t l = 0; l < rb->get_view_count(); l++) {
				Size2i vp_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, 0);
				RID source = fellow_post_source.is_valid() ? fellow_post_source : rb->get_internal_texture(l);
				RID dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, 0);
				copy_effects->gaussian_glow(source, dest, vp_size, environment_get_glow_strength(p_render_data->environment), true, environment_get_glow_hdr_luminance_cap(p_render_data->environment), environment_get_exposure(p_render_data->environment), environment_get_glow_bloom(p_render_data->environment), environment_get_glow_hdr_bleed_threshold(p_render_data->environment), environment_get_glow_hdr_bleed_scale(p_render_data->environment), luminance_texture, auto_exposure_scale);

				for (int i = 1; i < (max_glow_index + 1); i++) {
					source = dest;
					vp_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, i);
					dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, i);
					copy_effects->gaussian_glow(source, dest, vp_size, environment_get_glow_strength(p_render_data->environment));
				}
			}
			RD::get_singleton()->draw_command_end_label();
		} else if (Fellow::mobile_glow()) {
			// FellowEngine (rendering/fellow/post/mobile_glow, decision 0599): Forward+'s glow levels, each blurred from the
			// one above by the compute glow's pass in a raster pass; the tonemapper gathers them as Forward+'s does.
			RD::get_singleton()->draw_command_begin_label("Gaussian Glow (FellowEngine)");
			RID luminance_texture;
			if (RSG::camera_attributes->camera_attributes_uses_auto_exposure(p_render_data->camera_attributes)) {
				luminance_texture = fellow_mobile_exposure.is_valid() ? fellow_mobile_exposure : luminance->get_current_luminance_buffer(rb);
			}
			for (uint32_t l = 0; l < rb->get_view_count(); l++) {
				Size2i vp_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, 0);
				RID source = fellow_post_source.is_valid() ? fellow_post_source : rb->get_internal_texture(l);
				RID dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, 0);
				copy_effects->fellow_gaussian_glow_raster(source, dest, vp_size, environment_get_glow_strength(p_render_data->environment), true, environment_get_glow_hdr_luminance_cap(p_render_data->environment), environment_get_exposure(p_render_data->environment), environment_get_glow_bloom(p_render_data->environment), environment_get_glow_hdr_bleed_threshold(p_render_data->environment), environment_get_glow_hdr_bleed_scale(p_render_data->environment), luminance_texture, auto_exposure_scale, luminance_multiplier);

				for (int i = 1; i < (max_glow_index + 1); i++) {
					source = dest;
					vp_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, i);
					dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, i);
					copy_effects->fellow_gaussian_glow_raster(source, dest, vp_size, environment_get_glow_strength(p_render_data->environment), false, 16.0, 1.0, 0.0, 1.0, 1.0, RID(), 1.0, luminance_multiplier);
				}
			}
			RD::get_singleton()->draw_command_end_label();
		} else {
			// For the mobile renderer we blur down and up the mip chain. Which works out to (2*level-1) passes. This
			// allows us to gather our levels at low resolutions and ultimately save a lot of texture read bandwidth.
			// The tradeoff is that we need to use single-pass blur to minimize the number of render passes.

			RID source;
			RID dest;

			for (uint32_t l = 0; l < rb->get_view_count(); l++) {
				RD::get_singleton()->draw_command_begin_label("Gaussian Glow downsample");

				Size2i source_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_COLOR, 0);

				source = fellow_post_source.is_valid() ? fellow_post_source : rb->get_internal_texture(l);
				dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, 1); // Level 1 is quarter res.

				copy_effects->gaussian_glow_downsample_raster(source, dest, luminance_multiplier, source_size, environment_get_glow_strength(p_render_data->environment), true, environment_get_glow_hdr_luminance_cap(p_render_data->environment), environment_get_exposure(p_render_data->environment), environment_get_glow_bloom(p_render_data->environment), environment_get_glow_hdr_bleed_threshold(p_render_data->environment), environment_get_glow_hdr_bleed_scale(p_render_data->environment));

				Size2i vp_size;
				for (int i = 1; i < (max_glow_index + 1); i++) {
					source = dest;
					vp_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, i);
					dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, i + 1);

					copy_effects->gaussian_glow_downsample_raster(source, dest, luminance_multiplier, vp_size, environment_get_glow_strength(p_render_data->environment));
				}
				RD::get_singleton()->draw_command_end_label();
				RD::get_singleton()->draw_command_begin_label("Gaussian Glow upsample");

				if (max_glow_index <= 0) {
					// Only layer 1 is visible, just copy over.
					source = texture_storage->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK); // Technically a waste, but oh well. I'm not optimizing for the case of only level 1.
					vp_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, 2); // RB_TEX_BLUR_0 is double the size of RB_TEX_BLUR_1, so go up a mip level.
					dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, l, 2);
					RID blend_tex = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, 1);
					source_size = vp_size;

					copy_effects->gaussian_glow_upsample_raster(source, dest, blend_tex, luminance_multiplier, source_size, vp_size, glow_levels[0], 0.0, use_debanding);
				}

				for (int i = max_glow_index - 1; i >= 0; i--) {
					source = dest;
					source_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, i + 3);
					vp_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, i + 2); // RB_TEX_BLUR_0 is double the size of RB_TEX_BLUR_1, so go up a mip level.
					dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, l, i + 2);
					RID blend_tex = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, i + 1);

					copy_effects->gaussian_glow_upsample_raster(source, dest, blend_tex, luminance_multiplier, source_size, vp_size, glow_levels[i], i == (max_glow_index - 1) ? glow_levels[i + 1] : 1.0, use_debanding);
				}
				RD::get_singleton()->draw_command_end_label();
			}
		}
	}

	{
		RENDER_TIMESTAMP("Tonemap");
		RD::get_singleton()->draw_command_begin_label("Tonemap");

		RendererRD::ToneMapper::TonemapSettings tonemap;

		bool using_hdr = texture_storage->render_target_is_using_hdr(render_target);

		tonemap.exposure_texture = fellow_mobile_exposure.is_valid() ? fellow_mobile_exposure : luminance->get_current_luminance_buffer(rb);
		if (can_use_effects && RSG::camera_attributes->camera_attributes_uses_auto_exposure(p_render_data->camera_attributes) && tonemap.exposure_texture.is_valid()) {
			tonemap.use_auto_exposure = true;
			tonemap.auto_exposure_scale = auto_exposure_scale;
		} else {
			tonemap.exposure_texture = texture_storage->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
		}

		if (can_use_effects && p_render_data->environment.is_valid() && environment_get_glow_enabled(p_render_data->environment)) {
			tonemap.use_glow = true;
			tonemap.glow_mode = environment_get_glow_blend_mode(p_render_data->environment);
			tonemap.glow_intensity = tonemap.glow_mode == RSE::ENV_GLOW_BLEND_MODE_MIX ? environment_get_glow_mix(p_render_data->environment) : environment_get_glow_intensity(p_render_data->environment);
			for (int i = 0; i < RSE::MAX_GLOW_LEVELS; i++) {
				tonemap.glow_levels[i] = environment_get_glow_levels(p_render_data->environment)[i];
			}

			Size2i msize = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, 0);
			tonemap.glow_texture_size.x = msize.width;
			tonemap.glow_texture_size.y = msize.height;
			tonemap.glow_use_bicubic_upscale = glow_bicubic_upscale;

			if (can_use_storage || Fellow::mobile_glow()) { // FellowEngine: Forward+'s levels on Mobile too (decision 0599)
				tonemap.glow_texture = rb->get_texture(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1);
				tonemap.fellow_glow_levels = !can_use_storage;
			} else {
				tonemap.glow_texture = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, 0, 2, rb->get_view_count());
			}

			if (environment_get_glow_map(p_render_data->environment).is_valid()) {
				tonemap.glow_map_strength = environment_get_glow_map_strength(p_render_data->environment);
				tonemap.glow_map = texture_storage->texture_get_rd_texture(environment_get_glow_map(p_render_data->environment));
			} else {
				tonemap.glow_map_strength = 0.0f;
				tonemap.glow_map = texture_storage->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
			}

		} else {
			tonemap.glow_texture = texture_storage->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
			tonemap.glow_map = texture_storage->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
		}

		tonemap.use_fxaa = use_fxaa;
		tonemap.texture_size = Vector2i(color_size.x, color_size.y);

		if (p_render_data->environment.is_valid()) {
			// When we are using RGB10A2 render buffer format, our scene
			// is limited to a maximum of 2.0. In this case we should limit
			// the max white of tonemappers, specifically AgX which defaults
			// to a high white value.
			bool limit_agx_white = rb->get_base_data_format() == RD::DATA_FORMAT_A2B10G10R10_UNORM_PACK32;

			// When using HDR 2D, we use the parent window's output max value.
			// Otherwise, we're tonemapping to an SDR low bit depth buffer, so
			// we need to use SDR range with a max value of 1.0.
			float max_value = using_hdr ? p_render_data->window_output_max_value : 1.0;

			tonemap.tonemap_mode = environment_get_tone_mapper(p_render_data->environment);
			RendererEnvironmentStorage::TonemapParameters params = environment_get_tonemap_parameters(p_render_data->environment, limit_agx_white, max_value);
			tonemap.tonemapper_params[0] = params.tonemapper_params[0];
			tonemap.tonemapper_params[1] = params.tonemapper_params[1];
			tonemap.tonemapper_params[2] = params.tonemapper_params[2];
			tonemap.tonemapper_params[3] = params.tonemapper_params[3];
			tonemap.white = environment_get_white(p_render_data->environment, limit_agx_white, max_value);
			tonemap.exposure = environment_get_exposure(p_render_data->environment);
			tonemap.max_value = max_value;
		}

		tonemap.use_color_correction = false;
		tonemap.use_1d_color_correction = false;
		tonemap.color_correction_texture = texture_storage->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		tonemap.convert_to_srgb = !using_hdr;

		if (can_use_effects && p_render_data->environment.is_valid()) {
			tonemap.use_bcs = environment_get_adjustments_enabled(p_render_data->environment);
			tonemap.brightness = environment_get_adjustments_brightness(p_render_data->environment);
			tonemap.contrast = environment_get_adjustments_contrast(p_render_data->environment);
			tonemap.saturation = environment_get_adjustments_saturation(p_render_data->environment);
			if (environment_get_adjustments_enabled(p_render_data->environment) && environment_get_color_correction(p_render_data->environment).is_valid()) {
				tonemap.use_color_correction = true;
				tonemap.use_1d_color_correction = environment_get_use_1d_color_correction(p_render_data->environment);
				tonemap.color_correction_texture = texture_storage->texture_get_rd_texture(environment_get_color_correction(p_render_data->environment), !tonemap.convert_to_srgb);
			}
		}

		tonemap.luminance_multiplier = rb->get_luminance_multiplier();
		tonemap.view_count = rb->get_view_count();

		RID dest_fb;
		RD::DataFormat dest_fb_format;
		if (using_scaling_pass || use_smaa) {
			// If we use a spatial upscaler to upscale or SMAA to antialias we need to write our result into an intermediate buffer.
			// Note that this is cached so we only create the texture the first time.
			dest_fb_format = rb->get_base_data_format();
			RID dest_texture = rb->create_texture(SNAME("Tonemapper"), SNAME("destination"), dest_fb_format, RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT, RD::TEXTURE_SAMPLES_1, Size2i(), 0, 1, true, true);
			dest_fb = FramebufferCacheRD::get_singleton()->get_cache(dest_texture);
			tonemap.dest_texture_size = rb->get_internal_size();
		} else {
			// If we do a nearest or bilinear upscale, we just render into our render target and our shader will upscale automatically.
			// Target size in this case is lying as we never get our real target size communicated.
			// Bit nasty but...

			if (dest_is_msaa_2d) {
				dest_fb = FramebufferCacheRD::get_singleton()->get_cache(texture_storage->render_target_get_rd_texture_msaa(render_target));
				texture_storage->render_target_set_msaa_needs_resolve(render_target, true); // Make sure this gets resolved.
			} else {
				dest_fb = texture_storage->render_target_get_rd_framebuffer(render_target);
			}

			tonemap.dest_texture_size = texture_storage->render_target_get_size(render_target);
			tonemap.bilinear_filtering = scale_mode != RSE::VIEWPORT_SCALING_3D_MODE_NEAREST;
		}

		tonemap.debanding_mode = RendererRD::ToneMapper::TonemapSettings::DebandingMode::DEBANDING_MODE_DISABLED;
		if (rb->get_use_debanding() && !using_hdr) {
			if (use_smaa) {
				// SMAA will apply 8-bit debanding.
				if (!can_use_storage) {
					// When can_use_storage is false, the intermediate destination buffer will be 10 bit, so
					// additional tonemap debanding is needed.
					// This stage of debanding is especially needed for glow effects.
					tonemap.debanding_mode = RendererRD::ToneMapper::TonemapSettings::DebandingMode::DEBANDING_MODE_10_BIT;
				}
			} else {
				// The final destination buffer of this viewport will be 8-bit integer, so match that format.
				tonemap.debanding_mode = RendererRD::ToneMapper::TonemapSettings::DebandingMode::DEBANDING_MODE_8_BIT;
			}
		}

		// FellowEngine lens effects (post/lens/*, decision 0079).
		if (can_use_effects && Fellow::enabled()) {
			tonemap.fellow_chromatic_aberration = Fellow::lens_chromatic_aberration();
			tonemap.fellow_vignette = Fellow::lens_vignette();
			tonemap.fellow_vignette_smoothness = Fellow::lens_vignette_smoothness();
			tonemap.fellow_film_grain = Fellow::lens_film_grain();
			tonemap.fellow_grain_seed = float(RSG::rasterizer->get_frame_number() % 997u);
		}
		if (can_use_effects && Fellow::enabled()) {
			// Sharpening after TAA (decision 0110) and additive lens dirt (decision 0111).
			tonemap.fellow_sharpen = rb->get_use_taa() ? Fellow::sharpen_strength() : 0.0f;
			// The dirt is the environment's glow map: without one there is no dirt (not a brighter glow).
			if (p_render_data->environment.is_valid() && environment_get_glow_map(p_render_data->environment).is_valid()) {
				tonemap.fellow_lens_dirt = Fellow::lens_dirt_intensity();
			}
		}
		if (fellow_bloom_done && fellow_bloom) {
			// Bloom and lens flare (decisions 0112, 0113); the lens dirt (0111) lies on the bloom instead of the glow.
			tonemap.fellow_bloom = fellow_bloom->get_bloom();
			tonemap.fellow_bloom_intensity = Fellow::bloom_enabled() ? Fellow::bloom_intensity() : 0.0f;
			tonemap.fellow_shafts = fellow_bloom->get_shafts();
			tonemap.fellow_shafts_intensity = fellow_shafts_intensity;
			tonemap.fellow_flare = fellow_bloom->get_flare();
			tonemap.fellow_flare_intensity = Fellow::lens_flare_intensity();
			if (p_render_data->environment.is_valid() && environment_get_glow_map(p_render_data->environment).is_valid()) {
				tonemap.fellow_bloom_dirt = Fellow::lens_dirt_intensity();
			}
			tonemap.fellow_lens_dirt = 0.0f;
		}
		if (can_use_effects && Fellow::enabled()) {
			// White balance (decision 0114).
			const float temperature = Fellow::white_balance_temperature();
			const float tint = Fellow::white_balance_tint();
			if (temperature != 6500.0f || tint != 0.0f) {
				tonemap.fellow_white_balance = true;
				_fellow_white_balance_matrix(temperature, tint, tonemap.fellow_white_balance_matrix);
			}
		}
		if (fellow_local_done && fellow_exposure) {
			// Local exposure (decision 0106).
			tonemap.fellow_local_exposure = true;
			tonemap.fellow_local_grid = fellow_exposure->get_grid();
			tonemap.fellow_local_blurred = fellow_exposure->get_blurred();
			const Vector2 gs = fellow_exposure->get_grid_scale(rb->get_internal_size());
			tonemap.fellow_local_params[0] = Fellow::local_exposure_highlight_contrast();
			tonemap.fellow_local_params[1] = Fellow::local_exposure_shadow_contrast();
			tonemap.fellow_local_params[2] = Fellow::local_exposure_detail();
			tonemap.fellow_local_params[3] = Fellow::local_exposure_blurred_blend();
			tonemap.fellow_local_params[4] = gs.x;
			tonemap.fellow_local_params[5] = gs.y;
		}

		if (can_use_storage) {
			tone_mapper->tonemapper(color_texture, dest_fb, tonemap);
		} else {
			tone_mapper->tonemapper_mobile(color_texture, dest_fb, tonemap);
		}

		RD::get_singleton()->draw_command_end_label();
	}

	if (use_smaa) {
		RENDER_TIMESTAMP("SMAA");
		RD::get_singleton()->draw_command_begin_label("SMAA");

		bool using_hdr = texture_storage->render_target_is_using_hdr(render_target);

		RID dest_fb;
		if (using_scaling_pass) {
			rb->create_texture(SNAME("SMAA"), SNAME("destination"), rb->get_base_data_format(), RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT, RD::TEXTURE_SAMPLES_1, Size2i(), 0, 1, true, true);
		}
		if (rb->get_view_count() > 1) {
			for (uint32_t v = 0; v < rb->get_view_count(); v++) {
				RID source_texture = rb->get_texture_slice(SNAME("Tonemapper"), SNAME("destination"), v, 0);

				RID dest_texture;
				if (using_scaling_pass) {
					dest_texture = rb->get_texture_slice(SNAME("SMAA"), SNAME("destination"), v, 0);
				} else {
					dest_texture = texture_storage->render_target_get_rd_texture_slice(render_target, v);
				}
				dest_fb = FramebufferCacheRD::get_singleton()->get_cache(dest_texture);

				smaa->process(rb, source_texture, dest_fb, rb->get_use_debanding() && !using_hdr);
			}
		} else {
			RID source_texture = rb->get_texture(SNAME("Tonemapper"), SNAME("destination"));

			if (using_scaling_pass) {
				RID dest_texture = rb->create_texture(SNAME("SMAA"), SNAME("destination"), rb->get_base_data_format(), RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT, RD::TEXTURE_SAMPLES_1, Size2i(), 0, 1, true, true);
				dest_fb = FramebufferCacheRD::get_singleton()->get_cache(dest_texture);
			} else {
				if (dest_is_msaa_2d) {
					dest_fb = FramebufferCacheRD::get_singleton()->get_cache(texture_storage->render_target_get_rd_texture_msaa(render_target));
					texture_storage->render_target_set_msaa_needs_resolve(render_target, true); // Make sure this gets resolved.
				} else {
					dest_fb = texture_storage->render_target_get_rd_framebuffer(render_target);
				}
			}

			smaa->process(rb, source_texture, dest_fb, rb->get_use_debanding() && !using_hdr);
		}

		RD::get_singleton()->draw_command_end_label();
	}

	if (rb.is_valid() && using_scaling_pass) {
		RD::get_singleton()->draw_command_begin_label(spatial_upscaler ? spatial_upscaler->get_label() : "3D Viewport Scaling");

		if (spatial_upscaler) {
			spatial_upscaler->ensure_context(rb);

			for (uint32_t v = 0; v < rb->get_view_count(); v++) {
				RID source_texture = rb->get_texture_slice(use_smaa ? SNAME("SMAA") : SNAME("Tonemapper"), SNAME("destination"), v, 0);
				RID dest_texture = texture_storage->render_target_get_rd_texture_slice(render_target, v);

				spatial_upscaler->process(rb, source_texture, dest_texture);
			}
		} else {
			// If no spatial upscaler is set, we are using bilinear or nearest filtering for scaling.
			// This is only necessary if screen-space antialiasing is active, otherwise this happens automatically during tonemapping.
			RID source_texture = rb->get_texture(use_smaa ? SNAME("SMAA") : SNAME("Tonemapper"), SNAME("destination"));
			RID dest_texture = texture_storage->render_target_get_rd_texture(render_target);
			RID dest_fb = FramebufferCacheRD::get_singleton()->get_cache(dest_texture);
			copy_effects->copy_to_fb_rect(source_texture, dest_fb, Rect2i(Point2i(), rb->get_target_size()), false, false, false, false, RID(), rb->get_view_count() > 1, false, false, false, Rect2(), 1.0, scale_mode != RSE::VIEWPORT_SCALING_3D_MODE_NEAREST);
		}

		if (dest_is_msaa_2d) {
			// We can't upscale directly into our MSAA buffer so we need to do a copy
			RID source_texture = texture_storage->render_target_get_rd_texture(render_target);
			RID dest_fb = FramebufferCacheRD::get_singleton()->get_cache(texture_storage->render_target_get_rd_texture_msaa(render_target));
			copy_effects->copy_to_fb_rect(source_texture, dest_fb, Rect2i(Point2i(), rb->get_target_size()));

			texture_storage->render_target_set_msaa_needs_resolve(render_target, true); // Make sure this gets resolved.
		}

		RD::get_singleton()->draw_command_end_label();
	}

	texture_storage->render_target_disable_clear_request(render_target);
}

void RendererSceneRenderRD::_post_process_subpass(RID p_source_texture, RID p_framebuffer, const RenderDataRD *p_render_data) {
	RendererRD::TextureStorage *texture_storage = RendererRD::TextureStorage::get_singleton();
	RD::get_singleton()->draw_command_begin_label("Post Process Subpass");

	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	// FIXME: Our input it our internal_texture, shouldn't this be using internal_size ??
	// Seeing we don't support FSR in our mobile renderer right now target_size = internal_size...
	Size2i target_size = rb->get_target_size();
	bool can_use_effects = target_size.x >= 8 && target_size.y >= 8 && debug_draw == RSE::VIEWPORT_DEBUG_DRAW_DISABLED;

	RD::DrawListID draw_list = RD::get_singleton()->draw_list_switch_to_next_pass();

	RendererRD::ToneMapper::TonemapSettings tonemap;

	bool using_hdr = texture_storage->render_target_is_using_hdr(rb->get_render_target());

	if (p_render_data->environment.is_valid()) {
		// When we are using RGB10A2 render buffer format, our scene
		// is limited to a maximum of 2.0. In this case we should limit
		// the max white of tonemappers, specifically AgX which defaults
		// to a high white value.
		bool limit_agx_white = rb->get_base_data_format() == RD::DATA_FORMAT_A2B10G10R10_UNORM_PACK32;

		// When using HDR 2D, we use the parent window's output max value.
		// Otherwise, we're tonemapping to an SDR low bit depth buffer, so
		// we need to use SDR range with a max value of 1.0.
		float max_value = using_hdr ? p_render_data->window_output_max_value : 1.0;

		tonemap.tonemap_mode = environment_get_tone_mapper(p_render_data->environment);
		RendererEnvironmentStorage::TonemapParameters params = environment_get_tonemap_parameters(p_render_data->environment, limit_agx_white, max_value);
		tonemap.tonemapper_params[0] = params.tonemapper_params[0];
		tonemap.tonemapper_params[1] = params.tonemapper_params[1];
		tonemap.tonemapper_params[2] = params.tonemapper_params[2];
		tonemap.tonemapper_params[3] = params.tonemapper_params[3];
		tonemap.exposure = environment_get_exposure(p_render_data->environment);
		tonemap.white = environment_get_white(p_render_data->environment, limit_agx_white, max_value);
		tonemap.max_value = max_value;
	}

	// We don't support glow or auto exposure here, if they are needed, don't use subpasses!
	// The problem is that we need to use the result so far and process them before we can
	// apply this to our results.
	if (can_use_effects && p_render_data->environment.is_valid() && environment_get_glow_enabled(p_render_data->environment)) {
		ERR_FAIL_MSG("Glow is not supported when using subpasses.");
	}

	if (can_use_effects && RSG::camera_attributes->camera_attributes_uses_auto_exposure(p_render_data->camera_attributes)) {
		ERR_FAIL_MSG("Auto Exposure is not supported when using subpasses.");
	}

	tonemap.use_glow = false;
	tonemap.glow_texture = texture_storage->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
	tonemap.glow_map = texture_storage->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
	tonemap.use_auto_exposure = false;
	tonemap.exposure_texture = texture_storage->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);

	tonemap.use_color_correction = false;
	tonemap.use_1d_color_correction = false;
	tonemap.color_correction_texture = texture_storage->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
	tonemap.convert_to_srgb = !using_hdr;

	if (can_use_effects && p_render_data->environment.is_valid()) {
		tonemap.use_bcs = environment_get_adjustments_enabled(p_render_data->environment);
		tonemap.brightness = environment_get_adjustments_brightness(p_render_data->environment);
		tonemap.contrast = environment_get_adjustments_contrast(p_render_data->environment);
		tonemap.saturation = environment_get_adjustments_saturation(p_render_data->environment);
		if (environment_get_adjustments_enabled(p_render_data->environment) && environment_get_color_correction(p_render_data->environment).is_valid()) {
			tonemap.use_color_correction = true;
			tonemap.use_1d_color_correction = environment_get_use_1d_color_correction(p_render_data->environment);
			tonemap.color_correction_texture = texture_storage->texture_get_rd_texture(environment_get_color_correction(p_render_data->environment), !tonemap.convert_to_srgb);
		}
	}

	tonemap.texture_size = Vector2i(target_size.x, target_size.y);

	tonemap.luminance_multiplier = rb->get_luminance_multiplier();
	tonemap.view_count = rb->get_view_count();

	// FellowEngine lens effects (post/lens/*, decision 0079): the vignette and film grain in the subpass too (milestone
	// 379; the chromatic aberration reads other pixels, so it takes the Mobile renderer out of the subpass).
	if (can_use_effects && Fellow::enabled()) {
		tonemap.fellow_vignette = Fellow::lens_vignette();
		tonemap.fellow_vignette_smoothness = Fellow::lens_vignette_smoothness();
		tonemap.fellow_film_grain = Fellow::lens_film_grain();
		tonemap.fellow_grain_seed = float(RSG::rasterizer->get_frame_number() % 997u);
	}

	if (rb->get_use_debanding() && !using_hdr) {
		tonemap.debanding_mode = RendererRD::ToneMapper::TonemapSettings::DebandingMode::DEBANDING_MODE_8_BIT;
	} else {
		tonemap.debanding_mode = RendererRD::ToneMapper::TonemapSettings::DebandingMode::DEBANDING_MODE_DISABLED;
	}

	tone_mapper->tonemapper_subpass(draw_list, p_source_texture, RD::get_singleton()->framebuffer_get_format(p_framebuffer), tonemap);

	RD::get_singleton()->draw_command_end_label();
}

void RendererSceneRenderRD::_disable_clear_request(const RenderDataRD *p_render_data) {
	ERR_FAIL_COND(p_render_data->render_buffers.is_null());

	RendererRD::TextureStorage *texture_storage = RendererRD::TextureStorage::get_singleton();
	texture_storage->render_target_disable_clear_request(p_render_data->render_buffers->get_render_target());
}

bool RendererSceneRenderRD::_debug_draw_can_use_effects(RSE::ViewportDebugDraw p_debug_draw) {
	bool can_use_effects = true;
	switch (p_debug_draw) {
		// No debug draw, use camera effects
		case RSE::VIEWPORT_DEBUG_DRAW_DISABLED:
			can_use_effects = true;
			break;
		// Modes that completely override rendering to draw debug information should disable camera effects.
		case RSE::VIEWPORT_DEBUG_DRAW_UNSHADED:
		case RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW:
		case RSE::VIEWPORT_DEBUG_DRAW_WIREFRAME:
		case RSE::VIEWPORT_DEBUG_DRAW_VOXEL_GI_ALBEDO:
		case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_OMNI_LIGHTS:
		case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_SPOT_LIGHTS:
		case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_AREA_LIGHTS:
		case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_DECALS:
		case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_REFLECTION_PROBES:
		case RSE::VIEWPORT_DEBUG_DRAW_INTERNAL_BUFFER:
			can_use_effects = false;
			break;
		// Modes that draws information over part of the viewport needs camera effects because we see partially the normal draw mode.
		case RSE::VIEWPORT_DEBUG_DRAW_SHADOW_ATLAS:
		case RSE::VIEWPORT_DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS:
		case RSE::VIEWPORT_DEBUG_DRAW_DECAL_ATLAS:
		case RSE::VIEWPORT_DEBUG_DRAW_AREA_LIGHT_ATLAS:
		case RSE::VIEWPORT_DEBUG_DRAW_MOTION_VECTORS:
		// Modes that draws a buffer over viewport needs camera effects because if the buffer is not available it will be equivalent to normal draw mode.
		case RSE::VIEWPORT_DEBUG_DRAW_NORMAL_BUFFER:
		case RSE::VIEWPORT_DEBUG_DRAW_SSAO:
		case RSE::VIEWPORT_DEBUG_DRAW_SSIL:
		case RSE::VIEWPORT_DEBUG_DRAW_SDFGI:
		case RSE::VIEWPORT_DEBUG_DRAW_GI_BUFFER:
		case RSE::VIEWPORT_DEBUG_DRAW_OCCLUDERS:
			can_use_effects = true;
			break;
		// Other debug draw modes keep camera effects.
		case RSE::VIEWPORT_DEBUG_DRAW_LIGHTING:
		case RSE::VIEWPORT_DEBUG_DRAW_VOXEL_GI_LIGHTING:
		case RSE::VIEWPORT_DEBUG_DRAW_VOXEL_GI_EMISSION:
		case RSE::VIEWPORT_DEBUG_DRAW_SCENE_LUMINANCE:
		case RSE::VIEWPORT_DEBUG_DRAW_PSSM_SPLITS:
		case RSE::VIEWPORT_DEBUG_DRAW_SDFGI_PROBES:
		case RSE::VIEWPORT_DEBUG_DRAW_DISABLE_LOD:
			can_use_effects = true;
			break;
		default:
			break;
	}

	return can_use_effects;
}

void RendererSceneRenderRD::_render_buffers_debug_draw(const RenderDataRD *p_render_data) {
	RendererRD::LightStorage *light_storage = RendererRD::LightStorage::get_singleton();
	RendererRD::TextureStorage *texture_storage = RendererRD::TextureStorage::get_singleton();

	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	RID render_target = rb->get_render_target();

	if (debug_draw == RSE::VIEWPORT_DEBUG_DRAW_SHADOW_ATLAS) {
		if (p_render_data->shadow_atlas.is_valid()) {
			RID shadow_atlas_texture = RendererRD::LightStorage::get_singleton()->shadow_atlas_get_texture(p_render_data->shadow_atlas);

			if (shadow_atlas_texture.is_null()) {
				shadow_atlas_texture = texture_storage->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
			}

			Size2 rtsize = texture_storage->render_target_get_size(render_target);
			copy_effects->copy_to_fb_rect(shadow_atlas_texture, texture_storage->render_target_get_rd_framebuffer(render_target), Rect2i(Vector2(), rtsize / 2), false, true);
		}
	}

	if (debug_draw == RSE::VIEWPORT_DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS) {
		if (RendererRD::LightStorage::get_singleton()->directional_shadow_get_texture().is_valid()) {
			RID shadow_atlas_texture = RendererRD::LightStorage::get_singleton()->directional_shadow_get_texture();
			Size2i rtsize = texture_storage->render_target_get_size(render_target);
			RID dest_fb = texture_storage->render_target_get_rd_framebuffer(render_target);

			// Determine our display size, try and keep square by using the smallest edge.
			Size2i size = 2 * rtsize / 3;
			if (size.x < size.y) {
				size.y = size.x;
			} else if (size.y < size.x) {
				size.x = size.y;
			}

			copy_effects->copy_to_fb_rect(shadow_atlas_texture, dest_fb, Rect2i(Vector2(), size), false, true);

			// Visualize our view frustum to show coverage.
			for (int i = 0; i < p_render_data->render_shadow_count; i++) {
				RID light = p_render_data->render_shadows[i].light;
				RID base = light_storage->light_instance_get_base_light(light);

				if (light_storage->light_get_type(base) == RSE::LIGHT_DIRECTIONAL) {
					debug_effects->draw_shadow_frustum(light, p_render_data->scene_data->cam_projection, p_render_data->scene_data->cam_transform, dest_fb, Rect2(Size2(), size));
				}
			}
		}
	}

	if (debug_draw == RSE::VIEWPORT_DEBUG_DRAW_DECAL_ATLAS) {
		RID decal_atlas = RendererRD::TextureStorage::get_singleton()->decal_atlas_get_texture();

		if (decal_atlas.is_valid()) {
			Size2i rtsize = texture_storage->render_target_get_size(render_target);

			copy_effects->copy_to_fb_rect(decal_atlas, texture_storage->render_target_get_rd_framebuffer(render_target), Rect2i(Vector2(), rtsize / 2), false, false, true);
		}
	}

	if (debug_draw == RSE::VIEWPORT_DEBUG_DRAW_AREA_LIGHT_ATLAS) {
		RID area_light_atlas = RendererRD::TextureStorage::get_singleton()->area_light_atlas_get_texture();

		if (area_light_atlas.is_valid()) {
			Size2i rtsize = texture_storage->render_target_get_size(render_target);

			copy_effects->copy_to_fb_rect(area_light_atlas, texture_storage->render_target_get_rd_framebuffer(render_target), Rect2i(Vector2(), rtsize / 2), false, false, true);
		}
	}

	if (debug_draw == RSE::VIEWPORT_DEBUG_DRAW_SCENE_LUMINANCE) {
		RID luminance_texture = luminance->get_current_luminance_buffer(rb);
		if (luminance_texture.is_valid()) {
			Size2i rtsize = texture_storage->render_target_get_size(render_target);

			copy_effects->copy_to_fb_rect(luminance_texture, texture_storage->render_target_get_rd_framebuffer(render_target), Rect2(Vector2(), rtsize / 8), false, true);
		}
	}

	if (debug_draw == RSE::VIEWPORT_DEBUG_DRAW_INTERNAL_BUFFER) {
		Size2 rtsize = texture_storage->render_target_get_size(render_target);
		copy_effects->copy_to_fb_rect(rb->get_internal_texture(), texture_storage->render_target_get_rd_framebuffer(render_target), Rect2(Vector2(), rtsize), false, false);
	}

	if (debug_draw == RSE::VIEWPORT_DEBUG_DRAW_NORMAL_BUFFER && _render_buffers_get_normal_texture(rb).is_valid()) {
		Size2 rtsize = texture_storage->render_target_get_size(render_target);
		copy_effects->copy_to_fb_rect(_render_buffers_get_normal_texture(rb), texture_storage->render_target_get_rd_framebuffer(render_target), Rect2(Vector2(), rtsize), false, false, false, false, RID(), false, false, false, true);
	}

	if (debug_draw == RSE::VIEWPORT_DEBUG_DRAW_OCCLUDERS) {
		if (p_render_data->occluder_debug_tex.is_valid()) {
			Size2i rtsize = texture_storage->render_target_get_size(render_target);
			copy_effects->copy_to_fb_rect(texture_storage->texture_get_rd_texture(p_render_data->occluder_debug_tex), texture_storage->render_target_get_rd_framebuffer(render_target), Rect2i(Vector2(), rtsize), true, false);
		}
	}

	if (debug_draw == RSE::VIEWPORT_DEBUG_DRAW_MOTION_VECTORS && _render_buffers_get_velocity_texture(rb).is_valid()) {
		RID velocity = _render_buffers_get_velocity_texture(rb);
		RID depth = rb->get_depth_texture();
		RID dest_fb = texture_storage->render_target_get_rd_framebuffer(render_target);
		Size2i resolution = rb->get_internal_size();

		debug_effects->draw_motion_vectors(velocity, depth, dest_fb, p_render_data->scene_data->cam_projection, p_render_data->scene_data->cam_transform, p_render_data->scene_data->prev_cam_projection, p_render_data->scene_data->prev_cam_transform, resolution);
	}
}

RID RendererSceneRenderRD::render_buffers_get_default_voxel_gi_buffer() {
	return gi.default_voxel_gi_buffer;
}

RD::DataFormat RendererSceneRenderRD::_render_buffers_get_preferred_color_format() {
	return RD::DATA_FORMAT_R16G16B16A16_SFLOAT;
}

bool RendererSceneRenderRD::_render_buffers_can_be_storage() {
	return true;
}

void RendererSceneRenderRD::gi_set_use_half_resolution(bool p_enable) {
	gi.half_resolution = p_enable;
}

void RendererSceneRenderRD::positional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality) {
	ERR_FAIL_INDEX_MSG(p_quality, RSE::SHADOW_QUALITY_MAX, "Shadow quality too high, please see RenderingServer's ShadowQuality enum");

	if (shadows_quality != p_quality) {
		shadows_quality = p_quality;

		switch (shadows_quality) {
			case RSE::SHADOW_QUALITY_HARD: {
				penumbra_shadow_samples = 4;
				soft_shadow_samples = 0;
				shadows_quality_radius = 1.0;
			} break;
			case RSE::SHADOW_QUALITY_SOFT_VERY_LOW: {
				penumbra_shadow_samples = 4;
				soft_shadow_samples = 1;
				shadows_quality_radius = 1.5;
			} break;
			case RSE::SHADOW_QUALITY_SOFT_LOW: {
				penumbra_shadow_samples = 8;
				soft_shadow_samples = 4;
				shadows_quality_radius = 2.0;
			} break;
			case RSE::SHADOW_QUALITY_SOFT_MEDIUM: {
				penumbra_shadow_samples = 12;
				soft_shadow_samples = 8;
				shadows_quality_radius = 2.0;
			} break;
			case RSE::SHADOW_QUALITY_SOFT_HIGH: {
				penumbra_shadow_samples = 24;
				soft_shadow_samples = 16;
				shadows_quality_radius = 3.0;
			} break;
			case RSE::SHADOW_QUALITY_SOFT_ULTRA: {
				penumbra_shadow_samples = 32;
				soft_shadow_samples = 32;
				shadows_quality_radius = 4.0;
			} break;
			case RSE::SHADOW_QUALITY_MAX:
				break;
		}
		get_vogel_disk(penumbra_shadow_kernel, penumbra_shadow_samples);
		get_vogel_disk(soft_shadow_kernel, soft_shadow_samples);
	}

	_update_shader_quality_settings();
}

void RendererSceneRenderRD::directional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality) {
	ERR_FAIL_INDEX_MSG(p_quality, RSE::SHADOW_QUALITY_MAX, "Shadow quality too high, please see RenderingServer's ShadowQuality enum");

	if (directional_shadow_quality != p_quality) {
		directional_shadow_quality = p_quality;

		switch (directional_shadow_quality) {
			case RSE::SHADOW_QUALITY_HARD: {
				directional_penumbra_shadow_samples = 4;
				directional_soft_shadow_samples = 0;
				directional_shadow_quality_radius = 1.0;
			} break;
			case RSE::SHADOW_QUALITY_SOFT_VERY_LOW: {
				directional_penumbra_shadow_samples = 4;
				directional_soft_shadow_samples = 1;
				directional_shadow_quality_radius = 1.5;
			} break;
			case RSE::SHADOW_QUALITY_SOFT_LOW: {
				directional_penumbra_shadow_samples = 8;
				directional_soft_shadow_samples = 4;
				directional_shadow_quality_radius = 2.0;
			} break;
			case RSE::SHADOW_QUALITY_SOFT_MEDIUM: {
				directional_penumbra_shadow_samples = 12;
				directional_soft_shadow_samples = 8;
				directional_shadow_quality_radius = 2.0;
			} break;
			case RSE::SHADOW_QUALITY_SOFT_HIGH: {
				directional_penumbra_shadow_samples = 24;
				directional_soft_shadow_samples = 16;
				directional_shadow_quality_radius = 3.0;
			} break;
			case RSE::SHADOW_QUALITY_SOFT_ULTRA: {
				directional_penumbra_shadow_samples = 32;
				directional_soft_shadow_samples = 32;
				directional_shadow_quality_radius = 4.0;
			} break;
			case RSE::SHADOW_QUALITY_MAX:
				break;
		}
		get_vogel_disk(directional_penumbra_shadow_kernel, directional_penumbra_shadow_samples);
		get_vogel_disk(directional_soft_shadow_kernel, directional_soft_shadow_samples);
	}

	_update_shader_quality_settings();
}

void RendererSceneRenderRD::decals_set_filter(RSE::DecalFilter p_filter) {
	if (decals_filter == p_filter) {
		return;
	}
	decals_filter = p_filter;
	_update_shader_quality_settings();
}
void RendererSceneRenderRD::light_projectors_set_filter(RSE::LightProjectorFilter p_filter) {
	if (light_projectors_filter == p_filter) {
		return;
	}
	light_projectors_filter = p_filter;
	_update_shader_quality_settings();
}

void RendererSceneRenderRD::lightmaps_set_bicubic_filter(bool p_enable) {
	if (lightmap_filter_bicubic == p_enable) {
		return;
	}
	lightmap_filter_bicubic = p_enable;
	_update_shader_quality_settings();
}

void RendererSceneRenderRD::material_set_use_debanding(bool p_enable) {
	material_use_debanding = p_enable;
	_update_shader_quality_settings();
}

int RendererSceneRenderRD::get_roughness_layers() const {
	return sky.roughness_layers;
}

bool RendererSceneRenderRD::is_using_radiance_octmap_array() const {
	return sky.sky_use_octmap_array;
}

void RendererSceneRenderRD::_update_vrs(Ref<RenderSceneBuffersRD> p_render_buffers) {
	if (p_render_buffers.is_null()) {
		return;
	}

	RID render_target = p_render_buffers->get_render_target();
	if (render_target.is_null()) {
		// must be rendering reflection probes
		return;
	}

	if (vrs) {
		RendererRD::TextureStorage *texture_storage = RendererRD::TextureStorage::get_singleton();

		RSE::ViewportVRSMode vrs_mode = texture_storage->render_target_get_vrs_mode(render_target);
		if (vrs_mode != RSE::VIEWPORT_VRS_DISABLED) {
			RID vrs_texture = p_render_buffers->get_texture(RB_SCOPE_VRS, RB_TEXTURE);

			// We use get_cache_multipass instead of get_cache_multiview because the default behavior is for
			// our vrs_texture to be used as the VRS attachment. In this particular case we're writing to it
			// so it needs to be set as our color attachment

			Vector<RID> textures;
			textures.push_back(vrs_texture);

			Vector<RD::FramebufferPass> passes;
			RD::FramebufferPass pass;
			pass.color_attachments.push_back(0);
			passes.push_back(pass);

			RID vrs_fb = FramebufferCacheRD::get_singleton()->get_cache_multipass(textures, passes, p_render_buffers->get_view_count());

			vrs->update_vrs_texture(vrs_fb, p_render_buffers->get_render_target());
		}
	}
}

bool RendererSceneRenderRD::_needs_post_prepass_render(RenderDataRD *p_render_data, bool p_use_gi) {
	if (p_render_data->render_buffers.is_valid()) {
		if (p_render_data->render_buffers->has_custom_data(RB_SCOPE_SDFGI)) {
			return true;
		}
	}
	return false;
}

void RendererSceneRenderRD::_post_prepass_render(RenderDataRD *p_render_data, bool p_use_gi) {
	if (p_render_data->render_buffers.is_valid() && p_use_gi) {
		if (!p_render_data->render_buffers->has_custom_data(RB_SCOPE_SDFGI)) {
			return;
		}

		Ref<RendererRD::GI::SDFGI> sdfgi = p_render_data->render_buffers->get_custom_data(RB_SCOPE_SDFGI);
		sdfgi->update_probes(p_render_data->environment, sky.sky_owner.get_or_null(environment_get_sky(p_render_data->environment)));
	}
}

void RendererSceneRenderRD::render_scene(const Ref<RenderSceneBuffers> &p_render_buffers, const CameraData *p_camera_data, const CameraData *p_prev_camera_data, const PagedArray<RenderGeometryInstance *> &p_instances, const PagedArray<RID> &p_lights, const PagedArray<RID> &p_reflection_probes, const PagedArray<RID> &p_voxel_gi_instances, const PagedArray<RID> &p_decals, const PagedArray<RID> &p_lightmaps, const PagedArray<RID> &p_fog_volumes, RID p_environment, RID p_camera_attributes, RID p_compositor, RID p_shadow_atlas, RID p_occluder_debug_tex, RID p_reflection_atlas, RID p_reflection_probe, int p_reflection_probe_pass, float p_screen_mesh_lod_threshold, const RenderShadowData *p_render_shadows, int p_render_shadow_count, const RenderSDFGIData *p_render_sdfgi_regions, int p_render_sdfgi_region_count, float p_window_output_max_value, const RenderSDFGIUpdateData *p_sdfgi_update_data, RenderingServerTypes::RenderInfo *r_render_info) {
	RendererRD::LightStorage *light_storage = RendererRD::LightStorage::get_singleton();
	RendererRD::TextureStorage *texture_storage = RendererRD::TextureStorage::get_singleton();

	// getting this here now so we can direct call a bunch of things more easily
	ERR_FAIL_COND(p_render_buffers.is_null());
	Ref<RenderSceneBuffersRD> rb = p_render_buffers;
	ERR_FAIL_COND(rb.is_null());

	if (p_reflection_probe.is_null()) {
		texture_storage->fellow_update_dynamic_decal_atlas(); // FellowEngine (decision 0471): ViewportTexture projectors
		texture_storage->fellow_update_dynamic_area_light_atlas(); // FellowEngine (decision 0472): ViewportTexture area lights
	}

	// setup scene data
	RenderSceneDataRD scene_data;
	{
		// Our first camera is used by default
		scene_data.cam_transform = p_camera_data->main_transform;
		scene_data.cam_projection = p_camera_data->main_projection;
		scene_data.cam_orthogonal = p_camera_data->is_orthogonal;
		scene_data.camera_visible_layers = p_camera_data->visible_layers;
		scene_data.taa_jitter = p_camera_data->taa_jitter;
		scene_data.taa_frame_count = p_camera_data->taa_frame_count;
		{
			// FellowEngine (decision 0450): under a temporal filter the positional soft shadows filter with every other tap.
			const RSE::ViewportScaling3DMode scaling = rb->get_scaling_3d_mode();
			const bool temporal = rb->get_use_taa() || scaling == RSE::VIEWPORT_SCALING_3D_MODE_FSR2 || scaling == RSE::VIEWPORT_SCALING_3D_MODE_METALFX_TEMPORAL;
			scene_data.fellow_positional_soft_half_taps = temporal && Fellow::shadow_positional_soft_half_taps();
		}
		scene_data.main_cam_transform = p_camera_data->main_transform;
		scene_data.flip_y = !p_reflection_probe.is_valid();

		scene_data.view_count = p_camera_data->view_count;
		for (uint32_t v = 0; v < p_camera_data->view_count; v++) {
			scene_data.view_eye_offset[v] = p_camera_data->view_offset[v].origin;
			scene_data.view_projection[v] = p_camera_data->view_projection[v];
		}

		scene_data.prev_cam_transform = p_prev_camera_data->main_transform;
		scene_data.prev_cam_projection = p_prev_camera_data->main_projection;
		scene_data.prev_taa_jitter = p_prev_camera_data->taa_jitter;

		for (uint32_t v = 0; v < p_camera_data->view_count; v++) {
			scene_data.prev_view_projection[v] = p_prev_camera_data->view_projection[v];
		}

		scene_data.z_near = p_camera_data->main_projection.get_z_near();
		scene_data.z_far = p_camera_data->main_projection.get_z_far();

		// this should be the same for all cameras..
		const float lod_distance_multiplier = p_camera_data->main_projection.get_lod_multiplier();

		// Also, take into account resolution scaling for the multiplier, since we have more leeway with quality
		// degradation visibility. Conversely, allow upwards scaling, too, for increased mesh detail at high res.
		const float scaling_3d_scale = GLOBAL_GET_CACHED(float, "rendering/scaling_3d/scale");
		scene_data.lod_distance_multiplier = lod_distance_multiplier * (1.0 / scaling_3d_scale);

		if (get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_DISABLE_LOD) {
			scene_data.screen_mesh_lod_threshold = 0.0;
		} else {
			scene_data.screen_mesh_lod_threshold = p_screen_mesh_lod_threshold;
		}

		if (p_shadow_atlas.is_valid()) {
			int shadow_atlas_size = light_storage->shadow_atlas_get_size(p_shadow_atlas);
			scene_data.shadow_atlas_pixel_size.x = 1.0 / shadow_atlas_size;
			scene_data.shadow_atlas_pixel_size.y = 1.0 / shadow_atlas_size;
		}
		{
			int directional_shadow_size = light_storage->directional_shadow_get_size();
			scene_data.directional_shadow_pixel_size.x = 1.0 / directional_shadow_size;
			scene_data.directional_shadow_pixel_size.y = 1.0 / directional_shadow_size;
		}

		if (p_environment.is_valid()) {
			RID sky_rid = environment_get_sky(p_environment);
			if (sky_rid.is_valid()) {
				int radiance_size = sky.sky_get_radiance_size(sky_rid);
				scene_data.radiance_pixel_size = 1.0f / radiance_size;
				float uv_border_size = sky.sky_get_uv_border_size(sky_rid);
				scene_data.radiance_border_size = uv_border_size;
			}
		}

		if (p_reflection_atlas.is_valid()) {
			float border_size = light_storage->reflection_atlas_get_border_size(p_reflection_atlas);
			scene_data.reflection_atlas_border_size.x = border_size;
			scene_data.reflection_atlas_border_size.y = 1.0f - border_size * 2.0;
		}

		scene_data.time = time;
		scene_data.time_step = time_step;
	}

	//assign render data
	RenderDataRD render_data;
	{
		render_data.render_buffers = rb;
		render_data.scene_data = &scene_data;

		render_data.instances = &p_instances;
		render_data.lights = &p_lights;
		render_data.reflection_probes = &p_reflection_probes;
		render_data.voxel_gi_instances = &p_voxel_gi_instances;
		render_data.decals = &p_decals;
		render_data.lightmaps = &p_lightmaps;
		render_data.fog_volumes = &p_fog_volumes;
		render_data.environment = p_environment;
		render_data.compositor = p_compositor;
		render_data.camera_attributes = p_camera_attributes;
		render_data.shadow_atlas = p_shadow_atlas;
		render_data.occluder_debug_tex = p_occluder_debug_tex;
		render_data.reflection_atlas = p_reflection_atlas;
		render_data.reflection_probe = p_reflection_probe;
		render_data.reflection_probe_pass = p_reflection_probe_pass;

		render_data.render_shadows = p_render_shadows;
		render_data.render_shadow_count = p_render_shadow_count;
		render_data.render_sdfgi_regions = p_render_sdfgi_regions;
		render_data.render_sdfgi_region_count = p_render_sdfgi_region_count;
		render_data.sdfgi_update_data = p_sdfgi_update_data;
		render_data.window_output_max_value = p_window_output_max_value;

		render_data.render_info = r_render_info;

		if (p_render_buffers.is_valid() && p_reflection_probe.is_null()) {
			render_data.transparent_bg = texture_storage->render_target_get_transparent(rb->get_render_target());
			render_data.render_region = texture_storage->render_target_get_render_region(rb->get_render_target());
		}
	}

	PagedArray<RID> empty;

	if (get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_UNSHADED || get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW) {
		render_data.lights = &empty;
		render_data.reflection_probes = &empty;
		render_data.voxel_gi_instances = &empty;
		render_data.lightmaps = &empty;
	}

	if (get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_UNSHADED ||
			get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW ||
			get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_LIGHTING ||
			get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_PSSM_SPLITS) {
		render_data.decals = &empty;
	}

	Color clear_color;
	if (p_render_buffers.is_valid() && p_reflection_probe.is_null()) {
		clear_color = texture_storage->render_target_get_clear_request_color(rb->get_render_target());
	} else {
		clear_color = RSG::texture_storage->get_default_clear_color();
	}

	//calls _pre_opaque_render between depth pre-pass and opaque pass
	_render_scene(&render_data, clear_color);
}

void RendererSceneRenderRD::render_material(const Transform3D &p_cam_transform, const Projection &p_cam_projection, bool p_cam_orthogonal, const PagedArray<RenderGeometryInstance *> &p_instances, RID p_framebuffer, const Rect2i &p_region) {
	_render_material(p_cam_transform, p_cam_projection, p_cam_orthogonal, p_instances, p_framebuffer, p_region, 1.0);
}

void RendererSceneRenderRD::render_particle_collider_heightfield(RID p_collider, const Transform3D &p_transform, const PagedArray<RenderGeometryInstance *> &p_instances) {
	RendererRD::ParticlesStorage *particles_storage = RendererRD::ParticlesStorage::get_singleton();

	ERR_FAIL_COND(!particles_storage->particles_collision_is_heightfield(p_collider));
	Vector3 extents = particles_storage->particles_collision_get_extents(p_collider) * p_transform.basis.get_scale();
	Projection cm;
	cm.set_orthogonal(-extents.x, extents.x, -extents.z, extents.z, 0, extents.y * 2.0);

	Vector3 cam_pos = p_transform.origin;
	cam_pos.y += extents.y;

	Transform3D cam_xform;
	cam_xform.set_look_at(cam_pos, cam_pos - p_transform.basis.get_column(Vector3::AXIS_Y), -p_transform.basis.get_column(Vector3::AXIS_Z).normalized());

	RID fb = particles_storage->particles_collision_get_heightfield_framebuffer(p_collider);

	_render_particle_collider_heightfield(fb, cam_xform, cm, p_instances);
}

bool RendererSceneRenderRD::free(RID p_rid) {
	if (is_environment(p_rid)) {
		environment_free(p_rid);
	} else if (is_compositor(p_rid)) {
		compositor_free(p_rid);
	} else if (is_compositor_effect(p_rid)) {
		compositor_effect_free(p_rid);
	} else if (RSG::camera_attributes->owns_camera_attributes(p_rid)) {
		RSG::camera_attributes->camera_attributes_free(p_rid);
	} else if (gi.voxel_gi_instance_owns(p_rid)) {
		gi.voxel_gi_instance_free(p_rid);
	} else if (sky.sky_owner.owns(p_rid)) {
		sky.update_dirty_skys();
		sky.free_sky(p_rid);
	} else if (RendererRD::Fog::get_singleton()->owns_fog_volume_instance(p_rid)) {
		RendererRD::Fog::get_singleton()->fog_instance_free(p_rid);
	} else {
		return false;
	}

	return true;
}

void RendererSceneRenderRD::set_debug_draw_mode(RSE::ViewportDebugDraw p_debug_draw) {
	debug_draw = p_debug_draw;
}

void RendererSceneRenderRD::update() {
	sky.update_dirty_skys();
	// FellowEngine gas volumes (decision 0117): the steps queued since the last frame, inside this frame's timestamps.
	if (RendererRD::FellowGas *gas = RendererRD::FellowGas::get_singleton_if_exists()) {
		gas->process_pending();
	}
}

void RendererSceneRenderRD::set_time(double p_time, double p_step) {
	time = p_time;
	time_step = p_step;
}

void RendererSceneRenderRD::screen_space_roughness_limiter_set_active(bool p_enable, float p_amount, float p_limit) {
	screen_space_roughness_limiter = p_enable;
	screen_space_roughness_limiter_amount = p_amount;
	screen_space_roughness_limiter_limit = p_limit;
}

bool RendererSceneRenderRD::screen_space_roughness_limiter_is_active() const {
	return screen_space_roughness_limiter;
}

float RendererSceneRenderRD::screen_space_roughness_limiter_get_amount() const {
	return screen_space_roughness_limiter_amount;
}

float RendererSceneRenderRD::screen_space_roughness_limiter_get_limit() const {
	return screen_space_roughness_limiter_limit;
}

TypedArray<Image> RendererSceneRenderRD::bake_render_uv2(RID p_base, const TypedArray<RID> &p_material_overrides, const Size2i &p_image_size) {
	ERR_FAIL_COND_V_MSG(p_image_size.width <= 0, TypedArray<Image>(), "Image width must be greater than 0.");
	ERR_FAIL_COND_V_MSG(p_image_size.height <= 0, TypedArray<Image>(), "Image height must be greater than 0.");
	RD::TextureFormat tf;
	tf.format = RD::DATA_FORMAT_R8G8B8A8_UNORM;
	tf.width = p_image_size.width; // Always 64x64
	tf.height = p_image_size.height;
	tf.usage_bits = RD::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RD::TEXTURE_USAGE_CAN_COPY_FROM_BIT;

	RID albedo_alpha_tex = RD::get_singleton()->texture_create(tf, RD::TextureView());
	RID normal_tex = RD::get_singleton()->texture_create(tf, RD::TextureView());
	RID orm_tex = RD::get_singleton()->texture_create(tf, RD::TextureView());

	tf.format = RD::DATA_FORMAT_R16G16B16A16_SFLOAT;
	RID emission_tex = RD::get_singleton()->texture_create(tf, RD::TextureView());

	tf.format = RD::DATA_FORMAT_R32_SFLOAT;
	RID depth_write_tex = RD::get_singleton()->texture_create(tf, RD::TextureView());

	tf.usage_bits = RD::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | RD::TEXTURE_USAGE_CAN_COPY_FROM_BIT;
	tf.format = RD::get_singleton()->texture_is_format_supported_for_usage(RD::DATA_FORMAT_D32_SFLOAT, RD::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) ? RD::DATA_FORMAT_D32_SFLOAT : RD::DATA_FORMAT_X8_D24_UNORM_PACK32;
	RID depth_tex = RD::get_singleton()->texture_create(tf, RD::TextureView());

	Vector<RID> fb_tex;
	fb_tex.push_back(albedo_alpha_tex);
	fb_tex.push_back(normal_tex);
	fb_tex.push_back(orm_tex);
	fb_tex.push_back(emission_tex);
	fb_tex.push_back(depth_write_tex);
	fb_tex.push_back(depth_tex);

	RID fb = RD::get_singleton()->framebuffer_create(fb_tex);

	//RID sampled_light;

	RenderGeometryInstance *gi_inst = geometry_instance_create(p_base);
	ERR_FAIL_NULL_V(gi_inst, TypedArray<Image>());

	uint32_t sc = RSG::mesh_storage->mesh_get_surface_count(p_base);
	Vector<RID> materials;
	materials.resize(sc);

	for (uint32_t i = 0; i < sc; i++) {
		if (i < (uint32_t)p_material_overrides.size()) {
			materials.write[i] = p_material_overrides[i];
		}
	}

	gi_inst->set_surface_materials(materials);

	if (cull_argument.size() == 0) {
		cull_argument.push_back(nullptr);
	}
	cull_argument[0] = gi_inst;
	_render_uv2(cull_argument, fb, Rect2i(0, 0, p_image_size.width, p_image_size.height));

	geometry_instance_free(gi_inst);

	TypedArray<Image> ret;

	{
		PackedByteArray data = RD::get_singleton()->texture_get_data(albedo_alpha_tex, 0);
		Ref<Image> img = Image::create_from_data(p_image_size.width, p_image_size.height, false, Image::FORMAT_RGBA8, data);
		RD::get_singleton()->free_rid(albedo_alpha_tex);
		ret.push_back(img);
	}

	{
		PackedByteArray data = RD::get_singleton()->texture_get_data(normal_tex, 0);
		Ref<Image> img = Image::create_from_data(p_image_size.width, p_image_size.height, false, Image::FORMAT_RGBA8, data);
		RD::get_singleton()->free_rid(normal_tex);
		ret.push_back(img);
	}

	{
		PackedByteArray data = RD::get_singleton()->texture_get_data(orm_tex, 0);
		Ref<Image> img = Image::create_from_data(p_image_size.width, p_image_size.height, false, Image::FORMAT_RGBA8, data);
		RD::get_singleton()->free_rid(orm_tex);
		ret.push_back(img);
	}

	{
		PackedByteArray data = RD::get_singleton()->texture_get_data(emission_tex, 0);
		Ref<Image> img = Image::create_from_data(p_image_size.width, p_image_size.height, false, Image::FORMAT_RGBAH, data);
		RD::get_singleton()->free_rid(emission_tex);
		ret.push_back(img);
	}

	RD::get_singleton()->free_rid(depth_write_tex);
	RD::get_singleton()->free_rid(depth_tex);

	return ret;
}

PackedByteArray RendererSceneRenderRD::bake_render_area_light_atlas(const TypedArray<RID> &p_area_light_textures, const TypedArray<Rect2> &p_area_light_atlas_texture_rects, const Size2i &p_size, int p_mipmaps) {
	PackedByteArray data;
	ERR_FAIL_COND_V_MSG(p_mipmaps <= 0, data, "Mipmaps must be greater than 0");
	ERR_FAIL_COND_V_MSG(p_size.width < pow(2, p_mipmaps), data, "Image width must be greater than mipmaps to power of 2");
	ERR_FAIL_COND_V_MSG(p_size.height < pow(2, p_mipmaps), data, "Image height must be greater than mipmaps to power of 2");
	ERR_FAIL_COND_V_MSG(p_size.width != Math::nearest_power_of_2_templated(p_size.width) || p_size.height != Math::nearest_power_of_2_templated(p_size.height), data, "Image size must be a power of 2");
	ERR_FAIL_COND_V_MSG(p_area_light_textures.size() != p_area_light_atlas_texture_rects.size(), data, "Number of Texture2Ds and number of Rect2s must match");

	RD::TextureFormat tf;
	tf.format = RD::DATA_FORMAT_R8G8B8A8_UNORM;
	tf.width = p_size.width;
	tf.height = p_size.height;
	tf.mipmaps = p_mipmaps;
	tf.usage_bits = RD::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RD::TEXTURE_USAGE_CAN_COPY_TO_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_CAN_COPY_FROM_BIT | RD::TEXTURE_USAGE_CAN_COPY_TO_BIT;
	tf.shareable_formats.push_back(RD::DATA_FORMAT_R8G8B8A8_UNORM);
	RID area_light_atlas_texture = RD::get_singleton()->texture_create(tf, RD::TextureView());
	RD::get_singleton()->texture_clear(area_light_atlas_texture, Color(0, 0, 0, 0), 0, p_mipmaps, 0, 1);

	for (int t_idx = 0; t_idx < p_area_light_textures.size(); t_idx++) {
		RID texture = p_area_light_textures[t_idx];
		Rect2 uv_rect = p_area_light_atlas_texture_rects[t_idx];
		uv_rect.position = uv_rect.position.clampf(0.0, 1.0);
		uv_rect.size = uv_rect.size.clamp(Vector2(0.0, 0.0), Vector2(1.0 - uv_rect.position.x, 1.0 - uv_rect.position.y));
		Vector<RID> blur_textures;
		RID prev_blur_texture;

		for (int i = 0; i < p_mipmaps; i++) {
			RID mip_tex = RD::get_singleton()->texture_create_shared_from_slice(RD::TextureView(), area_light_atlas_texture, 0, i);
			Vector<RID> fb;
			fb.push_back(mip_tex);
			RID mip_fb = RD::get_singleton()->framebuffer_create(fb);

			Vector2i mip_size = p_size / pow(2, i);
			Vector2i mip_tex_size = uv_rect.size * mip_size;
			Rect2i uv_recti = Rect2i(uv_rect.position * mip_size, uv_rect.size * mip_size);
			RID rd_texture = RendererRD::TextureStorage::get_singleton()->texture_get_rd_texture(texture);

			RD::TextureFormat tf_blur;
			tf_blur.format = RD::DATA_FORMAT_R8G8B8A8_UNORM;
			tf_blur.width = mip_tex_size.width;
			tf_blur.height = mip_tex_size.height;
			tf_blur.texture_type = RD::TEXTURE_TYPE_2D;
			tf_blur.usage_bits = RD::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_CAN_COPY_TO_BIT;
			RID blur_tex = RD::get_singleton()->texture_create(tf_blur, RD::TextureView());
			blur_textures.push_back(blur_tex);

			if (i == 0) {
				Vector<Color> cc;
				cc.push_back(Color(0, 0, 0, 0));
				RID shared_tex = RD::get_singleton()->texture_create_shared_from_slice(RD::TextureView(), blur_tex, 0, 0);
				Vector<RID> fb_vec;
				fb_vec.push_back(shared_tex);
				RID blur_fb = RD::get_singleton()->framebuffer_create(fb_vec);
				RD::DrawListID rescale_draw_list = RD::get_singleton()->draw_list_begin(blur_fb, RD::DRAW_CLEAR_ALL, cc);
				copy_effects->copy_to_atlas_fb(rd_texture, blur_fb, Rect2(Vector2(0.0, 0.0), Vector2(1.0, 1.0)), rescale_draw_list);
				RD::get_singleton()->draw_list_end();

				copy_effects->copy_to_fb_rect(blur_tex, mip_fb, uv_recti);
				prev_blur_texture = blur_tex;
			} else {
				Rect2i copy_rect = Rect2i(Vector2i(0, 0), mip_tex_size);
				if (RendererSceneRenderRD::get_singleton()->_render_buffers_can_be_storage()) {
					copy_effects->gaussian_blur(prev_blur_texture, blur_tex, copy_rect, mip_tex_size, true);
				} else {
					copy_effects->gaussian_blur_raster(prev_blur_texture, blur_tex, copy_rect, mip_tex_size);
				}
				copy_effects->copy_to_fb_rect(blur_tex, mip_fb, uv_recti, false, false, false, false, RID(), false, false, true);
				prev_blur_texture = blur_tex;
			}
		}
		for (int i = 0; i < blur_textures.size(); i++) { // start at one, don't free original texture
			RD::get_singleton()->free_rid(blur_textures[i]);
		}
	}

	data = RD::get_singleton()->texture_get_data(area_light_atlas_texture, 0);
	RD::get_singleton()->free_rid(area_light_atlas_texture);
	return data;
}

void RendererSceneRenderRD::sdfgi_set_debug_probe_select(const Vector3 &p_position, const Vector3 &p_dir) {
	gi.sdfgi_debug_probe_pos = p_position;
	gi.sdfgi_debug_probe_dir = p_dir;
}

RendererSceneRenderRD *RendererSceneRenderRD::singleton = nullptr;

bool RendererSceneRenderRD::is_vrs_supported() const {
	return RD::get_singleton()->has_feature(RD::SUPPORTS_ATTACHMENT_VRS);
}

bool RendererSceneRenderRD::is_dynamic_gi_supported() const {
	// usable by default (unless low end = true)
	return true;
}

bool RendererSceneRenderRD::is_volumetric_supported() const {
	// usable by default (unless low end = true)
	return true;
}

uint32_t RendererSceneRenderRD::get_max_elements() const {
	return GLOBAL_GET_CACHED(uint32_t, "rendering/limits/cluster_builder/max_clustered_elements");
}

RendererSceneRenderRD::RendererSceneRenderRD() {
	singleton = this;
}

void RendererSceneRenderRD::init() {
	max_cluster_elements = get_max_elements();
	RendererRD::LightStorage::get_singleton()->set_max_cluster_elements(max_cluster_elements);

	/* Forward ID */
	forward_id_storage = create_forward_id_storage();

	/* Register the include files we make available by default to our users */
	{
		ShaderIncludeDB::register_built_in_include_file("godot/decal_data_inc.glsl", decal_data_inc_shader_glsl);
		ShaderIncludeDB::register_built_in_include_file("godot/light_data_inc.glsl", light_data_inc_shader_glsl);
		ShaderIncludeDB::register_built_in_include_file("godot/scene_data_inc.glsl", scene_data_inc_shader_glsl);
	}

	/* SKY SHADER */

	sky.init();

	/* GI */

	if (is_dynamic_gi_supported()) {
		gi.init(&sky);
	}

	{ //decals
		RendererRD::TextureStorage::get_singleton()->set_max_decals(max_cluster_elements);
	}

	{ //lights
	}

	if (is_volumetric_supported()) {
		RendererRD::Fog::get_singleton()->init_fog_shader(RendererRD::LightStorage::get_singleton()->get_max_directional_lights(), get_roughness_layers(), is_using_radiance_octmap_array());
	}

	RSG::camera_attributes->camera_attributes_set_dof_blur_bokeh_shape(RSE::DOFBokehShape(int(GLOBAL_GET("rendering/camera/depth_of_field/depth_of_field_bokeh_shape"))));
	RSG::camera_attributes->camera_attributes_set_dof_blur_quality(RSE::DOFBlurQuality(int(GLOBAL_GET("rendering/camera/depth_of_field/depth_of_field_bokeh_quality"))), GLOBAL_GET("rendering/camera/depth_of_field/depth_of_field_use_jitter"));
	use_physical_light_units = GLOBAL_GET("rendering/lights_and_shadows/use_physical_light_units");

	screen_space_roughness_limiter = GLOBAL_GET("rendering/anti_aliasing/screen_space_roughness_limiter/enabled");
	screen_space_roughness_limiter_amount = GLOBAL_GET("rendering/anti_aliasing/screen_space_roughness_limiter/amount");
	screen_space_roughness_limiter_limit = GLOBAL_GET("rendering/anti_aliasing/screen_space_roughness_limiter/limit");
	glow_bicubic_upscale = int(GLOBAL_GET("rendering/environment/glow/upscale_mode")) > 0;

	directional_penumbra_shadow_kernel = memnew_arr(float, 128);
	directional_soft_shadow_kernel = memnew_arr(float, 128);
	penumbra_shadow_kernel = memnew_arr(float, 128);
	soft_shadow_kernel = memnew_arr(float, 128);
	positional_soft_shadow_filter_set_quality(RSE::ShadowQuality(int(GLOBAL_GET("rendering/lights_and_shadows/positional_shadow/soft_shadow_filter_quality"))));
	directional_soft_shadow_filter_set_quality(RSE::ShadowQuality(int(GLOBAL_GET("rendering/lights_and_shadows/directional_shadow/soft_shadow_filter_quality"))));

	environment_set_volumetric_fog_volume_size(GLOBAL_GET("rendering/environment/volumetric_fog/volume_size"), GLOBAL_GET("rendering/environment/volumetric_fog/volume_depth"));
	environment_set_volumetric_fog_filter_active(GLOBAL_GET("rendering/environment/volumetric_fog/use_filter"));
	fog_use_legacy_blending = GLOBAL_GET("rendering/environment/fog/use_legacy_blending");

	decals_set_filter(RSE::DecalFilter(int(GLOBAL_GET("rendering/textures/decals/filter"))));
	light_projectors_set_filter(RSE::LightProjectorFilter(int(GLOBAL_GET("rendering/textures/light_projectors/filter"))));
	lightmaps_set_bicubic_filter(GLOBAL_GET("rendering/lightmapping/lightmap_gi/use_bicubic_filter"));
	material_set_use_debanding(GLOBAL_GET("rendering/anti_aliasing/quality/use_debanding"));

	cull_argument.set_page_pool(&cull_argument_pool);

	bool can_use_storage = _render_buffers_can_be_storage();
	bool can_use_vrs = is_vrs_supported();
	BitField<RendererRD::CopyEffects::RasterEffects> raster_effects = {};
	if (!can_use_storage) {
		raster_effects.set_flag(RendererRD::CopyEffects::RASTER_EFFECT_COPY);
		raster_effects.set_flag(RendererRD::CopyEffects::RASTER_EFFECT_GAUSSIAN_BLUR);

		// This path can be used to redirect certain devices to use the raster version of the effect, either due to performance, lack of capabilities, or driver errors.
		bool use_raster_for_octmaps = false;

		// Some devices may not support the A2B10G10R10 format as a storage image on the Mobile renderer.
		if (!RD::get_singleton()->texture_is_format_supported_for_usage(_render_buffers_get_preferred_color_format(), RD::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT)) {
			use_raster_for_octmaps = true;
		}

		if (use_raster_for_octmaps) {
			raster_effects.set_flag(RendererRD::CopyEffects::RASTER_EFFECT_OCTMAP);
		}
	}

	bokeh_dof = memnew(RendererRD::BokehDOF(!can_use_storage));
	copy_effects = memnew(RendererRD::CopyEffects(raster_effects));
	debug_effects = memnew(RendererRD::DebugEffects);
	luminance = memnew(RendererRD::Luminance(!can_use_storage));
	smaa = memnew(RendererRD::SMAA);
	tone_mapper = memnew(RendererRD::ToneMapper(!can_use_storage));
	if (can_use_vrs) {
		vrs = memnew(RendererRD::VRS);
	}
	if (can_use_storage) {
		fsr = memnew(RendererRD::FSR);
	}
#ifdef METAL_ENABLED
	mfx_spatial = memnew(RendererRD::MFXSpatialEffect);
#endif
	resolve_effects = memnew(RendererRD::Resolve(!can_use_storage));
}

RendererSceneRenderRD::~RendererSceneRenderRD() {
	if (forward_id_storage) {
		memdelete(forward_id_storage);
	}

	if (bokeh_dof) {
		memdelete(bokeh_dof);
	}
	if (copy_effects) {
		memdelete(copy_effects);
	}
	if (debug_effects) {
		memdelete(debug_effects);
	}
	if (luminance) {
		memdelete(luminance);
	}
	if (fellow_exposure) {
		memdelete(fellow_exposure);
		fellow_exposure = nullptr;
	}
	if (fellow_bloom) {
		memdelete(fellow_bloom);
		fellow_bloom = nullptr;
	}
	RendererRD::FellowGas::finalize();
	RendererRD::FellowStrands::finalize();
	RendererRD::FellowWeather::finalize();
	if (fellow_motion_blur) {
		memdelete(fellow_motion_blur);
	}
	if (smaa) {
		memdelete(smaa);
	}
	if (tone_mapper) {
		memdelete(tone_mapper);
	}
	if (vrs) {
		memdelete(vrs);
	}
	if (fsr) {
		memdelete(fsr);
	}
#ifdef METAL_ENABLED
	if (mfx_spatial) {
		memdelete(mfx_spatial);
	}
#endif

	if (resolve_effects) {
		memdelete(resolve_effects);
	}

	if (sky.sky_scene_state.uniform_set.is_valid() && RD::get_singleton()->uniform_set_is_valid(sky.sky_scene_state.uniform_set)) {
		RD::get_singleton()->free_rid(sky.sky_scene_state.uniform_set);
	}

	if (is_dynamic_gi_supported()) {
		gi.free();
	}
	RendererRD::FellowGICover::finalize(); // FellowEngine (decision 0437): after SDFGI, whose uniform sets read its data

	if (is_volumetric_supported()) {
		RendererRD::Fog::get_singleton()->free_fog_shader();
	}

	memdelete_arr(directional_penumbra_shadow_kernel);
	memdelete_arr(directional_soft_shadow_kernel);
	memdelete_arr(penumbra_shadow_kernel);
	memdelete_arr(soft_shadow_kernel);

	RSG::light_storage->directional_shadow_atlas_set_size(0);
	cull_argument.reset(); //avoid exit error
}

void RendererSceneRenderRD::fellow_create_versions_for_baking() {
	if (!fellow_motion_blur) {
		fellow_motion_blur = memnew(RendererRD::FellowMotionBlur);
	}
	if (!fellow_exposure) {
		fellow_exposure = memnew(RendererRD::FellowExposure);
	}
	if (!fellow_bloom) {
		fellow_bloom = memnew(RendererRD::FellowBloom);
	}
}

// FellowEngine: how its effects light what they draw (Forward+'s until milestone 375, shared with Mobile's gas).
RID RendererSceneRenderRD::_fellow_first_directional_light(const RenderDataRD *p_render_data) {
	// The first directional light of the frame, as LightStorage::update_light_buffers() numbers them (index 0).
	RendererRD::LightStorage *light_storage = RendererRD::LightStorage::get_singleton();
	for (uint32_t i = 0; i < (uint32_t)p_render_data->lights->size(); i++) {
		RID li = (*p_render_data->lights)[i];
		RID base = light_storage->light_instance_get_base_light(li);
		if (light_storage->light_get_type(base) == RSE::LIGHT_DIRECTIONAL && light_storage->light_directional_get_sky_mode(base) != RSE::LIGHT_DIRECTIONAL_SKY_MODE_SKY_ONLY) {
			return li;
		}
	}
	return RID();
}

void RendererSceneRenderRD::_fellow_rt_lighting(const RenderDataRD *p_render_data, const Ref<RenderSceneBuffersRD> &p_render_buffers, RID p_radiance_texture, FellowRTLighting &r_lighting) {
	RendererRD::LightStorage *light_storage = RendererRD::LightStorage::get_singleton();
	const Ref<RenderSceneBuffersRD> &rb = p_render_buffers;
	// The sun (the first directional light), in the scene shader's units.
	RID light_instance = _fellow_first_directional_light(p_render_data);
	if (light_instance.is_valid()) {
		RID light = light_storage->light_instance_get_base_light(light_instance);
		r_lighting.has_sun = true;
		r_lighting.sun_direction = light_storage->light_instance_get_base_transform(light_instance).basis.get_column(Vector3::AXIS_Z).normalized();
		float energy = light_storage->light_get_param(light, RSE::LIGHT_PARAM_ENERGY) * (light_storage->light_is_negative(light) ? -1.0f : 1.0f);
		energy *= is_using_physical_light_units() ? light_storage->light_get_param(light, RSE::LIGHT_PARAM_INTENSITY) : Math::PI;
		if (p_render_data->camera_attributes.is_valid()) {
			energy *= RSG::camera_attributes->camera_attributes_get_exposure_normalization_factor(p_render_data->camera_attributes);
		}
		// The hits are lit as the scene shader's Lambert diffuse (light × N·L / π) and stored as the "ambient light" the
		// albedo multiplies: the 1 / π here.
		energy /= Math::PI;
		// The sun behind a FellowWeather3D's clouds (decision 0132), as the scene's surfaces have it — the smoke, the
		// ray-traced bounces and the screen gather too (milestone 211: a chimney's smoke under an overcast sky was lit by
		// the whole sun while the square under it had a tenth).
		if (RendererRD::FellowWeather *weather = RendererRD::FellowWeather::get_singleton_if_exists()) {
			const RendererRD::FellowWeather::SkyState &sky_state = weather->get_sky_state();
			if (sky_state.sun_light.is_valid() && sky_state.sun_light == light && !weather->is_cloud_shadowing()) {
				energy *= sky_state.sun_factor;
			}
		}
		const Color c = light_storage->light_get_color(light).srgb_to_linear();
		r_lighting.sun_color = Color(c.r * energy, c.g * energy, c.b * energy);
		r_lighting.sun_shadow = light_storage->light_has_shadow(light);
	}
	// The environment's ambient light, as RenderSceneDataRD::update_ubo() gives it to the scene shader.
	RID env = p_render_data->environment;
	if (env.is_valid()) {
		const RSE::EnvironmentBG bg = environment_get_background(env);
		const RSE::EnvironmentAmbientSource src = environment_get_ambient_source(env);
		const float bg_energy = environment_get_bg_energy_multiplier(env);
		if (src == RSE::ENV_AMBIENT_SOURCE_BG && (bg == RSE::ENV_BG_CLEAR_COLOR || bg == RSE::ENV_BG_COLOR)) {
			const Color c = (bg == RSE::ENV_BG_CLEAR_COLOR ? RSG::texture_storage->get_default_clear_color() : environment_get_bg_color(env)).srgb_to_linear();
			r_lighting.ambient_color = Color(c.r * bg_energy, c.g * bg_energy, c.b * bg_energy, 0.0);
			r_lighting.use_ambient = true;
		} else {
			const float energy = environment_get_ambient_light_energy(env);
			const Color c = environment_get_ambient_light(env).srgb_to_linear();
			r_lighting.ambient_color = Color(c.r * energy, c.g * energy, c.b * energy, environment_get_ambient_sky_contribution(env));
			r_lighting.use_sky = (src == RSE::ENV_AMBIENT_SOURCE_BG && bg == RSE::ENV_BG_SKY) || src == RSE::ENV_AMBIENT_SOURCE_SKY;
			r_lighting.use_ambient = r_lighting.use_sky || src == RSE::ENV_AMBIENT_SOURCE_COLOR;
		}
		float ibl = 1.0f;
		RID sky_rid = environment_get_sky(env);
		if (p_render_data->camera_attributes.is_valid() && sky_rid.is_valid()) {
			const float current_exposure = RSG::camera_attributes->camera_attributes_get_exposure_normalization_factor(p_render_data->camera_attributes) * environment_get_bg_intensity(env) / rb->get_luminance_multiplier();
			ibl = current_exposure / MAX(0.001f, sky.sky_get_baked_exposure(sky_rid));
		}
		r_lighting.sky_factor = ibl * bg_energy;
		r_lighting.sky_xform = environment_get_sky_orientation(env).inverse();
	}
	r_lighting.radiance = p_radiance_texture;
	r_lighting.radiance_array = is_using_radiance_octmap_array();
	r_lighting.radiance_border[0] = p_render_data->scene_data->radiance_border_size;
	r_lighting.radiance_border[1] = 1.0f - p_render_data->scene_data->radiance_border_size * 2.0f;
	r_lighting.radiance_level = float(MAX(0, sky.roughness_layers - 1));
}

// FellowEngine rainbows (decision 0134; Forward+'s until milestone 376, shared with the Mobile renderer).
void RendererSceneRenderRD::_fellow_draw_rainbow(RendererRD::FellowRainbow *&r_rainbow, bool p_raster, const RenderDataRD *p_render_data, const Ref<RenderSceneBuffersRD> &p_render_buffers, const Projection &p_projection, RID p_color_framebuffer) {
	RendererRD::FellowWeather *weather = RendererRD::FellowWeather::get_singleton_if_exists();
	if (!weather) {
		return;
	}
	if (!r_rainbow && weather->get_state().rainbow_enabled) {
		// Made (its shader compiled on the worker threads) while the rain node that may show it is active, not at the
		// first bow: f364's first rain of a build waited 77 ms for the shader on the RTX (decision 0169).
		r_rainbow = memnew(RendererRD::FellowRainbow(p_raster));
	}
	if (weather->get_state().rainbow <= 0.0f || !p_render_data->lights) {
		return;
	}
	RendererRD::LightStorage *light_storage = RendererRD::LightStorage::get_singleton();
	RID light_instance;
	for (uint32_t i = 0; i < (uint32_t)p_render_data->lights->size(); i++) {
		RID li = (*p_render_data->lights)[i];
		RID base = light_storage->light_instance_get_base_light(li);
		if (light_storage->light_get_type(base) != RSE::LIGHT_DIRECTIONAL || light_storage->light_directional_get_sky_mode(base) == RSE::LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_ONLY) {
			continue;
		}
		light_instance = li;
		break;
	}
	if (light_instance.is_null()) {
		return;
	}
	RID light = light_storage->light_instance_get_base_light(light_instance);
	const Vector3 sun = light_storage->light_instance_get_base_transform(light_instance).basis.get_column(Vector3::AXIS_Z).normalized();
	if (sun.y < -0.01f) {
		return; // the sun below the horizon
	}
	float energy = light_storage->light_get_param(light, RSE::LIGHT_PARAM_ENERGY);
	if (is_using_physical_light_units()) {
		energy *= light_storage->light_get_param(light, RSE::LIGHT_PARAM_INTENSITY);
	} else {
		energy *= Math::PI; // as the colour passes' directional light (light_storage.cpp)
	}
	if (p_render_data->camera_attributes.is_valid()) {
		energy *= RSG::camera_attributes->camera_attributes_get_exposure_normalization_factor(p_render_data->camera_attributes);
	}
	const RendererRD::FellowWeather::SkyState &sky_state = weather->get_sky_state();
	const bool shadowing = weather->is_cloud_shadowing();
	if (!shadowing && sky_state.sun_light.is_valid() && sky_state.sun_light == light) {
		energy *= sky_state.sun_factor; // decision 0132
	}
	// The bow's peak a few hundredths of the sunlit white's brightness (E / pi): a fine bow against the sky, bright
	// against a dark rain cloud.
	const float k = 0.12f * MIN(weather->get_state().rainbow, 4.0f);
	if (!r_rainbow) {
		r_rainbow = memnew(RendererRD::FellowRainbow(p_raster));
	}
	RendererRD::FellowRainbow::Params params;
	params.color = p_render_buffers->get_internal_texture();
	params.depth = p_render_buffers->get_depth_texture();
	params.size = p_render_buffers->get_internal_size();
	Projection correction;
	correction.set_depth_correction(true, true, false);
	params.view_projection = correction * p_projection * Projection(p_render_data->scene_data->cam_transform.affine_inverse());
	params.color_framebuffer = p_color_framebuffer; // milestone 376: the Mobile renderer's (drawn, not dispatched)
	params.luminance_multiplier = p_render_buffers->get_luminance_multiplier();
	params.camera_position = p_render_data->scene_data->cam_transform.origin;
	params.sun_direction = sun;
	params.light = light_storage->light_get_color(light).srgb_to_linear() * (energy * k);
	if (shadowing) {
		const RendererRD::FellowWeather::CloudShadowState &cs = weather->get_cloud_shadow();
		const float sy = MAX(cs.sun_direction.y, 0.01f);
		params.cloud_shadow = cs.texture;
		params.cloud_shadow_origin = cs.origin;
		params.cloud_shadow_inv_extent = 1.0f / MAX(cs.extent, 1.0f);
		params.cloud_shadow_slope = Vector2(cs.sun_direction.x / sy, cs.sun_direction.z / sy);
		params.cloud_shadow_strength = cs.strength;
	}
	RENDER_TIMESTAMP("FellowEngine Rainbow");
	r_rainbow->process(params);
}

// FellowEngine sky atmosphere (decision 0108) and volumetric clouds (decision 0109): Forward+'s until milestone 378,
// shared with the Mobile renderer.
void RendererSceneRenderRD::_fellow_update_atmosphere(RenderDataRD *p_render_data, const Projection &p_projection) {
	RendererRD::LightStorage *light_storage = RendererRD::LightStorage::get_singleton();
	// The sky's first light (LIGHT0 in sky shaders): the first directional light visible in the sky.
	RID light_instance;
	for (uint32_t i = 0; i < (uint32_t)p_render_data->lights->size(); i++) {
		RID li = (*p_render_data->lights)[i];
		RID base = light_storage->light_instance_get_base_light(li);
		if (light_storage->light_get_type(base) != RSE::LIGHT_DIRECTIONAL || light_storage->light_directional_get_sky_mode(base) == RSE::LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_ONLY) {
			continue;
		}
		light_instance = li;
		break;
	}
	if (light_instance.is_null()) {
		return;
	}
	RID light = light_storage->light_instance_get_base_light(light_instance);
	if (!fellow_atmosphere) {
		fellow_atmosphere = memnew(RendererRD::FellowAtmosphere);
	}
	RendererRD::FellowAtmosphere::Params &params = fellow_atmosphere_params;
	params = RendererRD::FellowAtmosphere::Params();
	const float mie = Fellow::atmosphere_mie_scale();
	const float rayleigh = Fellow::atmosphere_rayleigh_scale();
	if (Fellow::atmosphere_srgb_rayleigh()) {
		// Rayleigh's lambda^-4 times a 5778 K sun, integrated against the sRGB channels' colour matching functions and
		// divided by the sun's own response (CIE 1931; green within 2 % of the 550 nm value): with these a
		// single-scattering sky renders within 1 % of the spectral one's colour, at every elevation.
		params.settings.rayleigh_scattering = Vector3(7.190e-3, 13.763e-3, 32.519e-3);
	}
	params.settings.rayleigh_scattering *= rayleigh;
	params.settings.mie_scattering *= mie;
	params.settings.mie_absorption *= mie;
	const float albedo = Fellow::atmosphere_ground_albedo();
	params.settings.ground_albedo = Vector3(albedo, albedo, albedo);
	params.sun_direction = light_storage->light_instance_get_base_transform(light_instance).basis.get_column(Vector3::AXIS_Z).normalized();
	// The sun's illuminance as sky shaders receive LIGHT0's (sky.cpp): energy (times the intensity with physical units,
	// times the exposure normalisation) and the linear colour.
	float energy = light_storage->light_get_param(light, RSE::LIGHT_PARAM_ENERGY);
	if (RendererSceneRenderRD::get_singleton()->is_using_physical_light_units()) {
		energy *= light_storage->light_get_param(light, RSE::LIGHT_PARAM_INTENSITY);
	}
	if (p_render_data->camera_attributes.is_valid()) {
		energy *= RSG::camera_attributes->camera_attributes_get_exposure_normalization_factor(p_render_data->camera_attributes);
	}
	if (!RendererSceneRenderRD::get_singleton()->is_using_physical_light_units()) {
		energy *= Math::PI; // the colour passes' directional light (light_storage.cpp): the sky's tables are per unit illuminance
	}
	params.sun_illuminance = light_storage->light_get_color(light).srgb_to_linear() * energy;
	// The air's sunlight under a FellowWeather3D's clouds (milestone 214), as the surfaces have it (the aerial
	// perspective's in-scattering; the tables are per unit illuminance, the sky drawn from them keeps the whole sun).
	params.sun_illuminance *= RendererRD::FellowWeather::indirect_light_factor(light);
	params.camera_position = p_render_data->scene_data->cam_transform.origin;
	params.ground_height = 0.0f;
	if (Fellow::atmosphere_sun_transmittance()) {
		// The sun's light at the camera through the atmosphere (Unreal's "atmosphere sun light"): the optical depth from
		// the camera's height towards the sun, as the transmittance table's.
		const RendererRD::FellowAtmosphere::Settings &st = params.settings;
		const double R = st.bottom_radius;
		const double top = st.top_radius;
		const Vector3 sd = params.sun_direction;
		const double h0 = MAX(0.0, double(params.camera_position.y - params.ground_height) * 0.001);
		const double ox = 0.0, oy = R + h0, oz = 0.0;
		const double b = oy * sd.y;
		const double c = oy * oy - top * top;
		const double disc = b * b - c;
		Color tint(1, 1, 1);
		// Below the horizon (the planet in the way) the sun is dark.
		const double bg = oy * sd.y;
		const double cg = oy * oy - R * R;
		const bool ground = bg < 0.0 && bg * bg - cg >= 0.0;
		if (ground) {
			tint = Color(0, 0, 0);
		} else if (disc > 0.0) {
			const double t_top = -b + Math::sqrt(disc);
			const int n = 40;
			const double dt = t_top / n;
			double od[3] = { 0.0, 0.0, 0.0 };
			for (int k = 0; k < n; k++) {
				const double t = (k + 0.5) * dt;
				const double px = ox + sd.x * t, py = oy + sd.y * t, pz = oz + sd.z * t;
				const double hh = MAX(0.0, Math::sqrt(px * px + py * py + pz * pz) - R);
				const double dr = Math::exp(-hh / st.rayleigh_height);
				const double dm = Math::exp(-hh / st.mie_height);
				const double doz = MAX(0.0, 1.0 - Math::abs(hh - st.ozone_center) / (0.5 * st.ozone_width));
				for (int ch = 0; ch < 3; ch++) {
					od[ch] += (st.rayleigh_scattering[ch] * dr + (st.mie_scattering + st.mie_absorption) * dm + st.ozone_absorption[ch] * doz) * dt;
				}
			}
			tint = Color(Math::exp(-od[0]), Math::exp(-od[1]), Math::exp(-od[2]));
		}
		RendererRD::LightStorage::get_singleton()->fellow_sun_tint_instance = light_instance;
		RendererRD::LightStorage::get_singleton()->fellow_sun_tint = tint;
	}
	Projection correction;
	correction.set_depth_correction(true, true, false);
	params.view_projection = correction * p_projection * Projection(p_render_data->scene_data->cam_transform.affine_inverse());
	params.aerial = Fellow::atmosphere_aerial_perspective();
	params.aerial_distance_scale = Fellow::atmosphere_aerial_distance_scale();
	RENDER_TIMESTAMP("FellowEngine Atmosphere");
	const bool fellow_tables_recomputed = fellow_atmosphere->update(params);
	fellow_atmosphere_valid = true;
	{
		// The camera's height for the sky shader (a global shader parameter, so that the sky need not read POSITION, which
		// makes Godot redraw its radiance every frame); the sky's radiance redrawn when what it shows changes beyond what
		// Godot watches (the light): the atmosphere's settings, the height by more than 100 m.
		RendererRD::MaterialStorage *material_storage = RendererRD::MaterialStorage::get_singleton();
		const float height_km = MAX(0.0f, float(params.camera_position.y - params.ground_height) * 0.001f);
		const StringName height_name = SNAME("fellow_atmosphere_camera_height");
		if (material_storage->global_shader_parameter_get_type_internal(height_name) == RSE::GLOBAL_VAR_TYPE_FLOAT && height_km != fellow_atmosphere_height_set) {
			material_storage->global_shader_parameter_set(height_name, height_km);
			fellow_atmosphere_height_set = height_km;
		}
		if (fellow_tables_recomputed || Math::abs(height_km - fellow_atmosphere_sky_height) > 0.1f) {
			fellow_atmosphere_sky_height = height_km;
			RID sky_rid = environment_get_sky(p_render_data->environment);
			RendererRD::SkyRD::Sky *sky_data = sky_rid.is_valid() ? sky.get_sky(sky_rid) : nullptr;
			if (sky_data) {
				sky_data->reflection.dirty = true;
			}
		}
	}

	// The tables as textures of the global shader parameters (declared by the project, shader_globals), set once.
	if (!fellow_atmosphere_globals_set) {
		fellow_atmosphere_globals_set = true;
		RendererRD::TextureStorage *texture_storage = RendererRD::TextureStorage::get_singleton();
		RendererRD::MaterialStorage *material_storage = RendererRD::MaterialStorage::get_singleton();
		fellow_atmosphere_sky_view_texture = texture_storage->texture_allocate();
		texture_storage->texture_rd_initialize(fellow_atmosphere_sky_view_texture, fellow_atmosphere->get_sky_view());
		fellow_atmosphere_transmittance_texture = texture_storage->texture_allocate();
		texture_storage->texture_rd_initialize(fellow_atmosphere_transmittance_texture, fellow_atmosphere->get_transmittance());
		const StringName names[2] = { SNAME("fellow_atmosphere_sky_view"), SNAME("fellow_atmosphere_transmittance") };
		const RID textures[2] = { fellow_atmosphere_sky_view_texture, fellow_atmosphere_transmittance_texture };
		for (int i = 0; i < 2; i++) {
			if (material_storage->global_shader_parameter_get_type_internal(names[i]) == RSE::GLOBAL_VAR_TYPE_SAMPLER2D) {
				material_storage->global_shader_parameter_set(names[i], textures[i]);
			} else {
				WARN_PRINT_ONCE("FellowEngine atmosphere: the project declares no global shader parameter fellow_atmosphere_sky_view / fellow_atmosphere_transmittance (sampler2D); the sky shader cannot read the tables.");
			}
		}
	}
}

void RendererSceneRenderRD::_fellow_process_clouds(RenderDataRD *p_render_data, const Ref<RenderSceneBuffersRD> &p_render_buffers, const Projection &p_projection, RID p_color_framebuffer) {
	RendererRD::LightStorage *light_storage = RendererRD::LightStorage::get_singleton();
	RID light_instance;
	for (uint32_t i = 0; i < (uint32_t)p_render_data->lights->size(); i++) {
		RID li = (*p_render_data->lights)[i];
		RID base = light_storage->light_instance_get_base_light(li);
		if (light_storage->light_get_type(base) != RSE::LIGHT_DIRECTIONAL || light_storage->light_directional_get_sky_mode(base) == RSE::LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_ONLY) {
			continue;
		}
		light_instance = li;
		break;
	}
	if (light_instance.is_null()) {
		fellow_clouds_history = false;
		return;
	}
	RID light = light_storage->light_instance_get_base_light(light_instance);
	if (!fellow_clouds) {
		fellow_clouds = memnew(RendererRD::FellowClouds);
	}
	RendererRD::FellowClouds::Params params;
	params.color = p_render_buffers->get_internal_texture();
	params.color_framebuffer = p_color_framebuffer; // milestone 378: the Mobile renderer's (drawn, not written)
	params.luminance_multiplier = p_render_buffers->get_luminance_multiplier();
	params.depth = p_render_buffers->get_depth_texture();
	params.size = p_render_buffers->get_internal_size();
	Projection correction;
	correction.set_depth_correction(true, true, false);
	params.view_projection = correction * p_projection * Projection(p_render_data->scene_data->cam_transform.affine_inverse());
	params.prev_view_projection = fellow_clouds_history ? fellow_clouds_last_view_projection : params.view_projection;
	params.camera_position = p_render_data->scene_data->cam_transform.origin;
	params.sun_direction = light_storage->light_instance_get_base_transform(light_instance).basis.get_column(Vector3::AXIS_Z).normalized();
	float energy = light_storage->light_get_param(light, RSE::LIGHT_PARAM_ENERGY);
	if (RendererSceneRenderRD::get_singleton()->is_using_physical_light_units()) {
		energy *= light_storage->light_get_param(light, RSE::LIGHT_PARAM_INTENSITY);
	}
	if (p_render_data->camera_attributes.is_valid()) {
		energy *= RSG::camera_attributes->camera_attributes_get_exposure_normalization_factor(p_render_data->camera_attributes);
	}
	if (!RendererSceneRenderRD::get_singleton()->is_using_physical_light_units()) {
		energy *= Math::PI; // as the colour passes' directional light (light_storage.cpp)
	}
	params.sun_illuminance = light_storage->light_get_color(light).srgb_to_linear() * energy;
	params.ambient = Color(0.25, 0.32, 0.45) * energy; // without the atmosphere: a blue sky's light
	params.ground_albedo = Fellow::atmosphere_ground_albedo();
	params.time = float(time);
	params.coverage = Fellow::clouds_coverage();
	params.density = Fellow::clouds_density();
	if (RendererRD::FellowWeather *weather = RendererRD::FellowWeather::get_singleton_if_exists()) {
		// A FellowWeather3D's sky (decision 0132).
		const RendererRD::FellowWeather::SkyState &weather_sky = weather->get_sky_state();
		if (weather_sky.active) {
			params.coverage = weather_sky.coverage;
			params.density = weather_sky.density;
		}
	}
	params.bottom_altitude = Fellow::clouds_altitude();
	params.thickness = Fellow::clouds_thickness();
	const float wind = Fellow::clouds_wind();
	params.wind = Vector2(wind, wind * 0.3f);
	if (fellow_atmosphere_valid && fellow_atmosphere) {
		params.atmosphere_transmittance = fellow_atmosphere->get_transmittance();
		params.atmosphere_sky_view = fellow_atmosphere->get_sky_view();
	}
	params.frame = fellow_clouds_frame++;
	params.interleaved = Fellow::clouds_interleaved();
	params.detail = Fellow::clouds_detail();
	params.realism = Fellow::clouds_realism(); // decision 0324
	params.domes = Fellow::clouds_domes(); // milestone 257
	params.light = Fellow::clouds_light_color();
	params.history_valid = fellow_clouds_history;
	// A lightning flash in the clouds (decision 0131), exposed as the scene's lights are.
	if (RendererRD::FellowWeather *weather = RendererRD::FellowWeather::get_singleton_if_exists()) {
		const RendererRD::FellowWeather::LightningState &ls = weather->get_lightning_state();
		if (ls.active) {
			float exposure = 1.0f;
			if (p_render_data->camera_attributes.is_valid()) {
				exposure = RSG::camera_attributes->camera_attributes_get_exposure_normalization_factor(p_render_data->camera_attributes);
			}
			params.flash = true;
			params.flash_position = ls.position;
			params.flash_color = ls.color * exposure;
			params.flash_radius = ls.radius;
		}
		// Rain shafts under the clouds (decision 0135).
		params.precipitation = weather->get_state().shafts;
		params.snow = weather->get_state().shafts_snow;
	}
	fellow_clouds->process(params);
	fellow_clouds_history = true;
	fellow_clouds_last_view_projection = params.view_projection;
}

// FellowEngine cloud shadows (decision 0133; Forward+'s until milestone 379, shared with the Mobile renderer): the volumetric clouds' shadow map for this render, with the layer the
// clouds pass will draw (a FellowWeather3D's coverage and density, or the project settings') and its sun — the first
// directional light that lights the sky, as the clouds' — and that light's index among the frame's directional lights
// (as LightStorage::update_light_buffers() numbers them), for the colour passes; and how grey the sky's light is under
// them.
void RendererSceneRenderRD::_fellow_process_cloud_shadow(RenderDataRD *p_render_data, bool p_allowed) {
	fellow_cloud_shadow_frame = false;
	RendererRD::FellowWeather::CloudShadowState cs;
	const float shadows = MIN(Fellow::clouds_shadows(), 1.0f);
	const float sky_light = MIN(Fellow::clouds_sky_light(), 1.0f);
	float overcast = 0.0f; // milestone 214
	if (p_allowed && Fellow::clouds_enabled() && (shadows > 0.0f || sky_light > 0.0f) && p_render_data->lights) {
		// The layer the clouds pass will draw.
		float coverage = Fellow::clouds_coverage();
		float density = Fellow::clouds_density();
		if (RendererRD::FellowWeather *weather = RendererRD::FellowWeather::get_singleton_if_exists()) {
			const RendererRD::FellowWeather::SkyState &weather_sky = weather->get_sky_state();
			if (weather_sky.active) {
				coverage = weather_sky.coverage;
				density = weather_sky.density;
			}
		}
		// The sky's light greys as the clouds close in: from none at a third of the sky covered to all of it at nine
		// tenths.
		const float c = CLAMP((coverage - 0.3f) / 0.6f, 0.0f, 1.0f);
		cs.sky_cover = sky_light * c * c * (3.0f - 2.0f * c);
		// The sky overcast (milestone 214): none with half of it covered (broken clouds: the clear sky's light between
		// them), all of it at 95 %.
		const float o = CLAMP((coverage - 0.5f) / 0.45f, 0.0f, 1.0f);
		overcast = sky_light * o * o * (3.0f - 2.0f * o);
		RendererRD::LightStorage *light_storage = RendererRD::LightStorage::get_singleton();
		RID light_instance;
		uint32_t light_index = 0;
		uint32_t directional = 0;
		for (uint32_t i = 0; i < (uint32_t)p_render_data->lights->size() && shadows > 0.0f; i++) {
			RID li = (*p_render_data->lights)[i];
			RID base = light_storage->light_instance_get_base_light(li);
			if (light_storage->light_get_type(base) != RSE::LIGHT_DIRECTIONAL || light_storage->light_directional_get_sky_mode(base) == RSE::LIGHT_DIRECTIONAL_SKY_MODE_SKY_ONLY) {
				continue; // not in the directional light buffer
			}
			if (directional >= RendererSceneRender::MAX_DIRECTIONAL_LIGHTS) {
				break;
			}
			if (light_storage->light_directional_get_sky_mode(base) != RSE::LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_ONLY) {
				light_instance = li;
				light_index = directional;
				break;
			}
			directional++;
		}
		if (light_instance.is_valid()) {
			if (!fellow_clouds) {
				fellow_clouds = memnew(RendererRD::FellowClouds);
			}
			RendererRD::FellowClouds::ShadowParams sp;
			sp.camera_position = p_render_data->scene_data->cam_transform.origin;
			sp.ground_height = 0.0f;
			sp.sun_direction = light_storage->light_instance_get_base_transform(light_instance).basis.get_column(Vector3::AXIS_Z).normalized();
			sp.time = float(time);
			sp.coverage = coverage;
			sp.density = density;
			sp.bottom_altitude = Fellow::clouds_altitude();
			sp.thickness = Fellow::clouds_thickness();
			const float wind = Fellow::clouds_wind();
			sp.wind = Vector2(wind, wind * 0.3f);
			sp.detail = Fellow::clouds_detail();
			sp.realism = Fellow::clouds_realism(); // decision 0324
			sp.domes = Fellow::clouds_domes(); // milestone 257
			RENDER_TIMESTAMP("FellowEngine Cloud Shadows");
			cs.texture = fellow_clouds->process_shadow(sp);
			cs.origin = fellow_clouds->get_shadow_origin();
			cs.extent = RendererRD::FellowClouds::SHADOW_EXTENT;
			cs.strength = cs.texture.is_valid() ? shadows : 0.0f;
			cs.light_index = light_index;
			cs.sun_direction = sp.sun_direction;
			cs.ground_height = sp.ground_height;
			cs.beyond = 1.0f - CLAMP(coverage, 0.0f, 1.0f);
		}
		cs.active = cs.strength > 0.0f || cs.sky_cover > 0.0f;
	}
	RendererRD::FellowWeather *weather = cs.active ? RendererRD::FellowWeather::get_singleton() : RendererRD::FellowWeather::get_singleton_if_exists();
	if (weather) {
		weather->set_cloud_shadow(cs);
	}
	fellow_cloud_shadow_frame = cs.active;
	// FellowEngine (milestone 214): how overcast the sky is, for the sky's shader — when the project declares
	// fellow_weather_overcast (a float shader global), as it declares the atmosphere's tables — and the sky's radiance
	// map (the scene's light from the sky: its ambient light, its reflections, SDFGI's and DDGI's sky, the smoke's) redrawn
	// as it changes: the sky's shader turns its light to an overcast sky's (showcase/shaders/atmosphere_sky.gdshader).
	if (p_allowed) {
		RendererRD::MaterialStorage *material_storage = RendererRD::MaterialStorage::get_singleton();
		const StringName overcast_name = SNAME("fellow_weather_overcast");
		const bool changed = Math::abs(overcast - fellow_overcast_set) > 0.01f || (overcast != fellow_overcast_set && (overcast == 0.0f || overcast >= sky_light));
		if (changed && material_storage->global_shader_parameter_get_type_internal(overcast_name) == RSE::GLOBAL_VAR_TYPE_FLOAT) {
			material_storage->global_shader_parameter_set(overcast_name, overcast);
			fellow_overcast_set = overcast;
			RID sky_rid = environment_get_sky(p_render_data->environment);
			RendererRD::SkyRD::Sky *sky_data = sky_rid.is_valid() ? sky.get_sky(sky_rid) : nullptr;
			if (sky_data) {
				sky_data->reflection.dirty = true;
			}
		}
	}
	// Showers (decision 0137): while a raining node asks, the rain the clouds let fall at the camera (the layer the
	// clouds pass draws), read back for it. Without the clouds the node rains as it is set.
	if (p_allowed && weather && weather->get_state().enabled && weather->get_state().showers > 0.0f && Fellow::clouds_enabled()) {
		RendererRD::FellowClouds::ShadowParams pp;
		pp.camera_position = p_render_data->scene_data->cam_transform.origin;
		pp.time = float(time);
		pp.coverage = Fellow::clouds_coverage();
		pp.density = Fellow::clouds_density();
		const RendererRD::FellowWeather::SkyState &weather_sky = weather->get_sky_state();
		if (weather_sky.active) {
			pp.coverage = weather_sky.coverage;
			pp.density = weather_sky.density;
		}
		pp.bottom_altitude = Fellow::clouds_altitude();
		pp.thickness = Fellow::clouds_thickness();
		const float wind = Fellow::clouds_wind();
		pp.wind = Vector2(wind, wind * 0.3f);
		if (!fellow_clouds) {
			fellow_clouds = memnew(RendererRD::FellowClouds);
		}
		RENDER_TIMESTAMP("FellowEngine Showers Probe");
		fellow_clouds->process_probe(pp);
	}
}

void RendererSceneRenderRD::_fellow_free_sky_effects() {
	if (fellow_atmosphere_sky_view_texture.is_valid()) {
		RendererRD::TextureStorage::get_singleton()->texture_free(fellow_atmosphere_sky_view_texture);
		fellow_atmosphere_sky_view_texture = RID();
	}
	if (fellow_atmosphere_transmittance_texture.is_valid()) {
		RendererRD::TextureStorage::get_singleton()->texture_free(fellow_atmosphere_transmittance_texture);
		fellow_atmosphere_transmittance_texture = RID();
	}
	if (fellow_atmosphere) {
		memdelete(fellow_atmosphere);
		fellow_atmosphere = nullptr;
	}
	if (fellow_clouds) {
		memdelete(fellow_clouds);
		fellow_clouds = nullptr;
	}
}

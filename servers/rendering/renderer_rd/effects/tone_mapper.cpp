/**************************************************************************/
/*  tone_mapper.cpp                                                       */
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

#include "tone_mapper.h"

#include "servers/rendering/renderer_rd/renderer_compositor_rd.h"
#include "servers/rendering/renderer_rd/storage_rd/material_storage.h"
#include "servers/rendering/renderer_rd/storage_rd/texture_storage.h"
#include "servers/rendering/renderer_rd/uniform_set_cache_rd.h"

#include "servers/rendering/fellow_settings.h"

using namespace RendererRD;

ToneMapper::ToneMapper(bool p_use_mobile_version) {
	using_mobile_version = p_use_mobile_version;
	if (using_mobile_version) {
		// Initialize tonemapper
		Vector<String> tonemap_modes;
		tonemap_modes.push_back("\n");
		tonemap_modes.push_back("\n#define USE_1D_LUT\n");
		tonemap_modes.push_back("\n#define SUBPASS\n");
		tonemap_modes.push_back("\n#define SUBPASS\n#define USE_1D_LUT\n");

		// multiview versions of our shaders
		tonemap_modes.push_back("\n#define USE_MULTIVIEW\n");
		tonemap_modes.push_back("\n#define USE_MULTIVIEW\n#define USE_1D_LUT\n");
		tonemap_modes.push_back("\n#define USE_MULTIVIEW\n#define SUBPASS\n");
		tonemap_modes.push_back("\n#define USE_MULTIVIEW\n#define SUBPASS\n#define USE_1D_LUT\n");

		tonemap_mobile.shader.initialize(tonemap_modes);

		if (!RendererCompositorRD::get_singleton()->is_xr_enabled()) {
			tonemap_mobile.shader.set_variant_enabled(TONEMAP_MOBILE_MODE_NORMAL_MULTIVIEW, false);
			tonemap_mobile.shader.set_variant_enabled(TONEMAP_MOBILE_MODE_1D_LUT_MULTIVIEW, false);
			tonemap_mobile.shader.set_variant_enabled(TONEMAP_MOBILE_MODE_SUBPASS_MULTIVIEW, false);
			tonemap_mobile.shader.set_variant_enabled(TONEMAP_MOBILE_MODE_SUBPASS_1D_LUT_MULTIVIEW, false);
		}

		tonemap_mobile.shader_version = tonemap_mobile.shader.version_create();

		for (int i = 0; i < TONEMAP_MODE_MAX; i++) {
			if (tonemap_mobile.shader.is_variant_enabled(i)) {
				tonemap_mobile.pipelines[i].setup(tonemap_mobile.shader.version_get_shader(tonemap_mobile.shader_version, i), RD::RENDER_PRIMITIVE_TRIANGLES, RD::PipelineRasterizationState(), RD::PipelineMultisampleState(), RD::PipelineDepthStencilState(), RD::PipelineColorBlendState::create_disabled(), 0);
			} else {
				tonemap_mobile.pipelines[i].clear();
			}
		}

	} else {
		// Initialize tonemapper
		Vector<String> tonemap_modes;
		tonemap_modes.push_back("\n");
		tonemap_modes.push_back("\n#define USE_GLOW_FILTER_BICUBIC\n");
		tonemap_modes.push_back("\n#define USE_1D_LUT\n");
		tonemap_modes.push_back("\n#define USE_GLOW_FILTER_BICUBIC\n#define USE_1D_LUT\n");

		// multiview versions of our shaders
		tonemap_modes.push_back("\n#define USE_MULTIVIEW\n");
		tonemap_modes.push_back("\n#define USE_MULTIVIEW\n#define USE_GLOW_FILTER_BICUBIC\n");
		tonemap_modes.push_back("\n#define USE_MULTIVIEW\n#define USE_1D_LUT\n");
		tonemap_modes.push_back("\n#define USE_MULTIVIEW\n#define USE_GLOW_FILTER_BICUBIC\n#define USE_1D_LUT\n");

		tonemap.shader.initialize(tonemap_modes);

		if (!RendererCompositorRD::get_singleton()->is_xr_enabled()) {
			tonemap.shader.set_variant_enabled(TONEMAP_MODE_NORMAL_MULTIVIEW, false);
			tonemap.shader.set_variant_enabled(TONEMAP_MODE_BICUBIC_GLOW_FILTER_MULTIVIEW, false);
			tonemap.shader.set_variant_enabled(TONEMAP_MODE_1D_LUT_MULTIVIEW, false);
			tonemap.shader.set_variant_enabled(TONEMAP_MODE_BICUBIC_GLOW_FILTER_1D_LUT_MULTIVIEW, false);
		}

		tonemap.shader_version = tonemap.shader.version_create();

		for (int i = 0; i < TONEMAP_MODE_MAX; i++) {
			if (tonemap.shader.is_variant_enabled(i)) {
				tonemap.pipelines[i].setup(tonemap.shader.version_get_shader(tonemap.shader_version, i), RD::RENDER_PRIMITIVE_TRIANGLES, RD::PipelineRasterizationState(), RD::PipelineMultisampleState(), RD::PipelineDepthStencilState(), RD::PipelineColorBlendState::create_disabled(), 0);
			} else {
				tonemap.pipelines[i].clear();
			}
		}
	}
}

ToneMapper::~ToneMapper() {
	if (fellow_local_ubo.is_valid()) {
		RD::get_singleton()->free_rid(fellow_local_ubo);
	}
	if (using_mobile_version) {
		tonemap_mobile.shader.version_free(tonemap_mobile.shader_version);
	} else {
		tonemap.shader.version_free(tonemap.shader_version);
	}
}

void ToneMapper::tonemapper(RID p_source_color, RID p_dst_framebuffer, const TonemapSettings &p_settings) {
	ERR_FAIL_COND_MSG(using_mobile_version, "Can't use the non mobile version of the tonemapper with the Mobile renderer.");
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);
	MaterialStorage *material_storage = MaterialStorage::get_singleton();
	ERR_FAIL_NULL(material_storage);

	memset(&tonemap.push_constant, 0, sizeof(TonemapPushConstant));

	tonemap.push_constant.flags |= p_settings.use_bcs ? TONEMAP_FLAG_USE_BCS : 0;
	tonemap.push_constant.bcs[0] = p_settings.brightness;
	tonemap.push_constant.bcs[1] = p_settings.contrast;
	tonemap.push_constant.bcs[2] = p_settings.saturation;

	tonemap.push_constant.flags |= p_settings.use_glow ? TONEMAP_FLAG_USE_GLOW : 0;
	tonemap.push_constant.glow_intensity = p_settings.glow_intensity;
	tonemap.push_constant.glow_map_strength = p_settings.glow_map_strength;
	tonemap.push_constant.glow_levels[0] = p_settings.glow_levels[0]; // clean this up to just pass by pointer or something
	tonemap.push_constant.glow_levels[1] = p_settings.glow_levels[1];
	tonemap.push_constant.glow_levels[2] = p_settings.glow_levels[2];
	tonemap.push_constant.glow_levels[3] = p_settings.glow_levels[3];
	tonemap.push_constant.glow_levels[4] = p_settings.glow_levels[4];
	tonemap.push_constant.glow_levels[5] = p_settings.glow_levels[5];
	tonemap.push_constant.glow_levels[6] = p_settings.glow_levels[6];
	tonemap.push_constant.glow_texture_size[0] = p_settings.glow_texture_size.x;
	tonemap.push_constant.glow_texture_size[1] = p_settings.glow_texture_size.y;
	tonemap.push_constant.glow_mode = p_settings.glow_mode;

	int mode = p_settings.glow_use_bicubic_upscale ? TONEMAP_MODE_BICUBIC_GLOW_FILTER : TONEMAP_MODE_NORMAL;
	if (p_settings.use_1d_color_correction) {
		mode += 2;
	}

	tonemap.push_constant.tonemapper = p_settings.tonemap_mode;
	tonemap.push_constant.tonemapper_params[0] = p_settings.tonemapper_params[0];
	tonemap.push_constant.tonemapper_params[1] = p_settings.tonemapper_params[1];
	tonemap.push_constant.tonemapper_params[2] = p_settings.tonemapper_params[2];
	tonemap.push_constant.tonemapper_params[3] = p_settings.tonemapper_params[3];
	tonemap.push_constant.flags |= p_settings.use_auto_exposure ? TONEMAP_FLAG_USE_AUTO_EXPOSURE : 0;
	tonemap.push_constant.exposure = p_settings.exposure;
	tonemap.push_constant.white = p_settings.white;
	tonemap.push_constant.auto_exposure_scale = p_settings.auto_exposure_scale;
	tonemap.push_constant.luminance_multiplier = p_settings.luminance_multiplier;
	tonemap.push_constant.output_max_value = MAX(p_settings.max_value, 1.0f);

	tonemap.push_constant.flags |= p_settings.use_color_correction ? TONEMAP_FLAG_USE_COLOR_CORRECTION : 0;

	tonemap.push_constant.flags |= p_settings.use_fxaa ? TONEMAP_FLAG_USE_FXAA : 0;
	if (p_settings.debanding_mode == TonemapSettings::DEBANDING_MODE_8_BIT) {
		tonemap.push_constant.flags |= TONEMAP_FLAG_USE_8_BIT_DEBANDING;
	}
	tonemap.push_constant.pixel_size[0] = 1.0 / p_settings.texture_size.x;
	tonemap.push_constant.pixel_size[1] = 1.0 / p_settings.texture_size.y;

	tonemap.push_constant.flags |= p_settings.convert_to_srgb ? TONEMAP_FLAG_CONVERT_TO_SRGB : 0;

	if (p_settings.view_count > 1) {
		// Use USE_MULTIVIEW versions
		mode += 4;
	}

	RID default_sampler = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	RID default_mipmap_sampler = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	RID nearest_sampler = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);

	RD::Uniform u_source_color(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ p_settings.bilinear_filtering ? default_sampler : nearest_sampler, p_source_color }));

	RD::Uniform u_exposure_texture;
	u_exposure_texture.uniform_type = RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_exposure_texture.binding = 0;
	u_exposure_texture.append_id(default_sampler);
	u_exposure_texture.append_id(p_settings.exposure_texture);

	RD::Uniform u_glow_texture;
	u_glow_texture.uniform_type = RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_glow_texture.binding = 0;
	u_glow_texture.append_id(default_mipmap_sampler);
	u_glow_texture.append_id(p_settings.glow_texture);

	RD::Uniform u_glow_map;
	u_glow_map.uniform_type = RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_glow_map.binding = 1;
	u_glow_map.append_id(default_mipmap_sampler);
	u_glow_map.append_id(p_settings.glow_map);

	RD::Uniform u_color_correction_texture;
	u_color_correction_texture.uniform_type = RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_color_correction_texture.binding = 0;
	u_color_correction_texture.append_id(default_sampler);
	u_color_correction_texture.append_id(p_settings.color_correction_texture);

	RID shader = tonemap.shader.version_get_shader(tonemap.shader_version, mode);
	ERR_FAIL_COND(shader.is_null());

	// FellowEngine (postfx/tonemap_specialized, decision 0055): the decisions the shader makes from the push constants,
	// as specialization constants (the same tests on the same values), so that the pipeline holds only this frame's paths.
	uint32_t fellow_spec = 0;
	if (Fellow::tonemap_specialized()) {
		const TonemapPushConstant &pc = tonemap.push_constant;
		fellow_spec = 1u << 0;
		const uint32_t flag_bits[7] = { TONEMAP_FLAG_USE_BCS, TONEMAP_FLAG_USE_GLOW, TONEMAP_FLAG_USE_AUTO_EXPOSURE, TONEMAP_FLAG_USE_COLOR_CORRECTION, TONEMAP_FLAG_USE_FXAA, TONEMAP_FLAG_USE_8_BIT_DEBANDING, TONEMAP_FLAG_CONVERT_TO_SRGB };
		for (uint32_t i = 0; i < 7; i++) {
			fellow_spec |= (pc.flags & flag_bits[i]) ? (1u << (1 + i)) : 0u;
		}
		// Tone mappers 0-3 (linear, Reinhard, filmic, ACES); AgX (and any other value) is the shader's last branch.
		fellow_spec |= pc.tonemapper < 4 ? (1u << (8 + pc.tonemapper)) : 0u;
		// Glow modes: add, screen, soft light, mix (replace is the last branch).
		fellow_spec |= pc.glow_mode == RSE::ENV_GLOW_BLEND_MODE_ADDITIVE ? (1u << 12) : 0u;
		fellow_spec |= pc.glow_mode == RSE::ENV_GLOW_BLEND_MODE_SCREEN ? (1u << 13) : 0u;
		fellow_spec |= pc.glow_mode == RSE::ENV_GLOW_BLEND_MODE_SOFTLIGHT ? (1u << 14) : 0u;
		fellow_spec |= pc.glow_mode == RSE::ENV_GLOW_BLEND_MODE_MIX ? (1u << 15) : 0u;
		for (uint32_t i = 0; i < 7; i++) {
			fellow_spec |= pc.glow_levels[i] > 0.0001f ? (1u << (16 + i)) : 0u;
		}
		fellow_spec |= pc.glow_map_strength > 0.001f ? (1u << 23) : 0u;
		// Lens effects (decision 0079): in the specialized pipelines only.
		if (p_settings.view_count == 1) {
			tonemap.push_constant.fellow_lens_a = Math::make_half_float(p_settings.fellow_chromatic_aberration) | (uint32_t(Math::make_half_float(p_settings.fellow_vignette)) << 16);
			tonemap.push_constant.fellow_lens_b = Math::make_half_float(p_settings.fellow_vignette_smoothness) | (uint32_t(Math::make_half_float(p_settings.fellow_film_grain)) << 16);
			tonemap.push_constant.fellow_grain_seed = p_settings.fellow_grain_seed;
			tonemap.push_constant.fellow_aspect = p_settings.texture_size.y > 0 ? float(p_settings.texture_size.x) / float(p_settings.texture_size.y) : 1.0f;
			fellow_spec |= p_settings.fellow_chromatic_aberration != 0.0f ? (1u << 24) : 0u;
			fellow_spec |= p_settings.fellow_vignette > 0.0f ? (1u << 25) : 0u;
			fellow_spec |= p_settings.fellow_film_grain > 0.0f ? (1u << 26) : 0u;
			// Local exposure (decision 0106).
			fellow_spec |= (p_settings.fellow_local_exposure && p_settings.fellow_local_grid.is_valid() && p_settings.fellow_local_blurred.is_valid()) ? (1u << 27) : 0u;
			fellow_spec |= p_settings.fellow_sharpen > 0.0f ? (1u << 28) : 0u;
			fellow_spec |= (p_settings.fellow_lens_dirt > 0.0f && p_settings.glow_map.is_valid() && (pc.flags & TONEMAP_FLAG_USE_GLOW)) ? (1u << 29) : 0u;
			// Bloom, lens flare, white balance (decisions 0112-0114).
			const bool bloom = p_settings.fellow_bloom.is_valid() && p_settings.fellow_bloom_intensity > 0.0f;
			const bool flare = p_settings.fellow_flare.is_valid() && p_settings.fellow_flare_intensity > 0.0f;
			const bool shafts = p_settings.fellow_shafts.is_valid() && p_settings.fellow_shafts_intensity > 0.0f;
			fellow_spec |= (bloom || flare || shafts || p_settings.fellow_white_balance) ? (1u << 30) : 0u;
		}
	}

	// Set 4 (decision 0106): the local exposure's grid, blurred luminance and parameters; bound for every pipeline (the
	// shader declares them), white textures when unused.
	const bool fellow_local = (fellow_spec & (1u << 27)) != 0;
	const bool fellow_grade = (fellow_spec & (1u << 30)) != 0;
	const bool fellow_bloom = fellow_grade && p_settings.fellow_bloom.is_valid() && p_settings.fellow_bloom_intensity > 0.0f;
	const bool fellow_flare = fellow_grade && p_settings.fellow_flare.is_valid() && p_settings.fellow_flare_intensity > 0.0f;
	const bool fellow_shafts = fellow_grade && p_settings.fellow_shafts.is_valid() && p_settings.fellow_shafts_intensity > 0.0f;
	_fellow_local_ubo(p_settings, fellow_spec & ((1u << 27) | (1u << 28) | (1u << 29) | (1u << 30)), fellow_grade);
	TextureStorage *texture_storage = TextureStorage::get_singleton();
	RD::Uniform u_local_grid(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ default_sampler, fellow_local ? p_settings.fellow_local_grid : texture_storage->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE) }));
	RD::Uniform u_local_blurred(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 1, Vector<RID>({ default_sampler, fellow_local ? p_settings.fellow_local_blurred : texture_storage->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_WHITE) }));
	RD::Uniform u_local_params(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 2, Vector<RID>({ fellow_local_ubo }));
	RD::Uniform u_bloom(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 3, Vector<RID>({ default_sampler, fellow_bloom ? p_settings.fellow_bloom : texture_storage->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_WHITE) }));
	RD::Uniform u_flare(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 4, Vector<RID>({ default_sampler, fellow_flare ? p_settings.fellow_flare : texture_storage->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_WHITE) }));
	RD::Uniform u_shafts(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 5, Vector<RID>({ default_sampler, fellow_shafts ? p_settings.fellow_shafts : texture_storage->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_WHITE) }));

	RD::DrawListID draw_list = RD::get_singleton()->draw_list_begin(p_dst_framebuffer);
	RD::get_singleton()->draw_list_bind_render_pipeline(draw_list, tonemap.pipelines[mode].get_render_pipeline(RD::INVALID_ID, RD::get_singleton()->framebuffer_get_format(p_dst_framebuffer), false, RD::get_singleton()->draw_list_get_current_pass(), fellow_spec));
	RD::get_singleton()->draw_list_bind_uniform_set(draw_list, uniform_set_cache->get_cache(shader, 0, u_source_color), 0);
	RD::get_singleton()->draw_list_bind_uniform_set(draw_list, uniform_set_cache->get_cache(shader, 1, u_exposure_texture), 1);
	RD::get_singleton()->draw_list_bind_uniform_set(draw_list, uniform_set_cache->get_cache(shader, 2, u_glow_texture, u_glow_map), 2);
	RD::get_singleton()->draw_list_bind_uniform_set(draw_list, uniform_set_cache->get_cache(shader, 3, u_color_correction_texture), 3);
	RD::get_singleton()->draw_list_bind_uniform_set(draw_list, uniform_set_cache->get_cache(shader, 4, u_local_grid, u_local_blurred, u_local_params, u_bloom, u_flare, u_shafts), 4);

	RD::get_singleton()->draw_list_set_push_constant(draw_list, &tonemap.push_constant, sizeof(TonemapPushConstant));
	RD::get_singleton()->draw_list_draw(draw_list, false, 1u, 3u);
	RD::get_singleton()->draw_list_end();
}

void ToneMapper::_fellow_local_ubo(const TonemapSettings &p_settings, bool p_update, bool p_grade) {
	if (fellow_local_ubo.is_null()) {
		Vector<uint8_t> zeros;
		zeros.resize(FELLOW_LOCAL_UBO_SIZE);
		zeros.fill(0);
		fellow_local_ubo = RD::get_singleton()->uniform_buffer_create(FELLOW_LOCAL_UBO_SIZE, zeros);
	}
	if (!p_update) {
		return;
	}
	const bool bloom = p_grade && p_settings.fellow_bloom.is_valid() && p_settings.fellow_bloom_intensity > 0.0f;
	const bool flare = p_grade && p_settings.fellow_flare.is_valid() && p_settings.fellow_flare_intensity > 0.0f;
	const bool shafts = p_grade && p_settings.fellow_shafts.is_valid() && p_settings.fellow_shafts_intensity > 0.0f;
	float data[FELLOW_LOCAL_UBO_SIZE / 4] = {};
	for (int i = 0; i < 8; i++) {
		data[i] = p_settings.fellow_local_params[i];
	}
	data[8] = p_settings.fellow_sharpen;
	data[9] = p_settings.fellow_lens_dirt;
	data[10] = bloom ? p_settings.fellow_bloom_intensity : 0.0f;
	data[11] = flare ? p_settings.fellow_flare_intensity : 0.0f;
	data[12] = (p_grade && p_settings.fellow_white_balance) ? 1.0f : 0.0f;
	data[13] = bloom ? p_settings.fellow_bloom_dirt : 0.0f;
	data[14] = shafts ? p_settings.fellow_shafts_intensity : 0.0f;
	data[15] = p_settings.auto_exposure_scale; // the Mobile tone mapper's (milestone 380); Forward+'s is a push constant
	for (int c = 0; c < 3; c++) {
		for (int r = 0; r < 3; r++) {
			data[16 + c * 4 + r] = p_settings.fellow_white_balance_matrix[c * 3 + r];
		}
	}
	RD::get_singleton()->buffer_update(fellow_local_ubo, 0, FELLOW_LOCAL_UBO_SIZE, data);
}

uint32_t ToneMapper::_fellow_mobile_bits(const TonemapSettings &p_settings, bool p_textures) {
	// FellowEngine (milestone 379, decision 0536): the Forward+ tone mapper's lens effects (decision 0079) and grading
	// (0112-0116) and local exposure (0106) on the Mobile renderer, one view only; in the post-processing subpass
	// (p_textures false) the effects that need neither other pixels nor the uniform buffer (which cannot be written while
	// the subpass's draw list is open): the vignette and film grain.
	tonemap_mobile.push_constant.fellow_lens_a = 0;
	tonemap_mobile.push_constant.fellow_lens_b = 0;
	tonemap_mobile.push_constant.fellow_grain_seed = 0.0f;
	if (p_settings.view_count != 1) {
		return 0;
	}
	tonemap_mobile.push_constant.fellow_lens_a = Math::make_half_float(p_settings.fellow_chromatic_aberration) | (uint32_t(Math::make_half_float(p_settings.fellow_vignette)) << 16);
	tonemap_mobile.push_constant.fellow_lens_b = Math::make_half_float(p_settings.fellow_vignette_smoothness) | (uint32_t(Math::make_half_float(p_settings.fellow_film_grain)) << 16);
	tonemap_mobile.push_constant.fellow_grain_seed = p_settings.fellow_grain_seed;
	uint32_t bits = 0;
	bits |= p_settings.fellow_vignette > 0.0f ? TONEMAP_MOBILE_FLAG_FELLOW_VIGNETTE : 0u;
	bits |= p_settings.fellow_film_grain > 0.0f ? TONEMAP_MOBILE_FLAG_FELLOW_FILM_GRAIN : 0u;
	if (p_textures) {
		bits |= p_settings.fellow_white_balance ? TONEMAP_MOBILE_FLAG_FELLOW_GRADE : 0u;
		bits |= p_settings.fellow_chromatic_aberration != 0.0f ? TONEMAP_MOBILE_FLAG_FELLOW_CHROMATIC_ABERRATION : 0u;
		bits |= (p_settings.fellow_local_exposure && p_settings.fellow_local_grid.is_valid() && p_settings.fellow_local_blurred.is_valid()) ? TONEMAP_MOBILE_FLAG_FELLOW_LOCAL_EXPOSURE : 0u;
		const bool bloom = p_settings.fellow_bloom.is_valid() && p_settings.fellow_bloom_intensity > 0.0f;
		const bool flare = p_settings.fellow_flare.is_valid() && p_settings.fellow_flare_intensity > 0.0f;
		const bool shafts = p_settings.fellow_shafts.is_valid() && p_settings.fellow_shafts_intensity > 0.0f;
		bits |= (bloom || flare || shafts) ? TONEMAP_MOBILE_FLAG_FELLOW_GRADE : 0u;
	}
	return bits;
}

void ToneMapper::tonemapper_mobile(RID p_source_color, RID p_dst_framebuffer, const TonemapSettings &p_settings) {
	ERR_FAIL_COND_MSG(!using_mobile_version, "Can't use the mobile version of the tonemapper with the clustered renderer.");
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);
	MaterialStorage *material_storage = MaterialStorage::get_singleton();
	ERR_FAIL_NULL(material_storage);

	memset(&tonemap_mobile.push_constant, 0, sizeof(TonemapPushConstantMobile));

	tonemap_mobile.push_constant.bcs[0] = p_settings.brightness;
	tonemap_mobile.push_constant.bcs[1] = p_settings.contrast;
	tonemap_mobile.push_constant.bcs[2] = p_settings.saturation;

	tonemap_mobile.push_constant.src_pixel_size[0] = 1.0 / p_settings.texture_size.x;
	tonemap_mobile.push_constant.src_pixel_size[1] = 1.0 / p_settings.texture_size.y;
	tonemap_mobile.push_constant.dest_pixel_size[0] = 1.0 / p_settings.dest_texture_size.x;
	tonemap_mobile.push_constant.dest_pixel_size[1] = 1.0 / p_settings.dest_texture_size.y;
	tonemap_mobile.push_constant.glow_intensity = p_settings.glow_intensity;
	tonemap_mobile.push_constant.glow_map_strength = p_settings.glow_map_strength;

	tonemap_mobile.push_constant.exposure = p_settings.exposure;
	tonemap_mobile.push_constant.white = p_settings.white;
	tonemap_mobile.push_constant.luminance_multiplier = p_settings.luminance_multiplier;
	tonemap_mobile.push_constant.output_max_value = MAX(p_settings.max_value, 1.0f);

	tonemap_mobile.push_constant.tonemapper_params[0] = p_settings.tonemapper_params[0];
	tonemap_mobile.push_constant.tonemapper_params[1] = p_settings.tonemapper_params[1];
	tonemap_mobile.push_constant.tonemapper_params[2] = p_settings.tonemapper_params[2];
	tonemap_mobile.push_constant.tonemapper_params[3] = p_settings.tonemapper_params[3];

	uint32_t spec_constant = 0;
	spec_constant |= p_settings.use_bcs ? TONEMAP_MOBILE_FLAG_USE_BCS : 0;
	spec_constant |= p_settings.use_glow ? TONEMAP_MOBILE_FLAG_USE_GLOW : 0;
	spec_constant |= p_settings.glow_map_strength > 0.01 ? TONEMAP_MOBILE_FLAG_USE_GLOW_MAP : 0;
	spec_constant |= p_settings.use_color_correction ? TONEMAP_MOBILE_FLAG_USE_COLOR_CORRECTION : 0;
	spec_constant |= p_settings.use_fxaa ? TONEMAP_MOBILE_FLAG_USE_FXAA : 0;
	spec_constant |= p_settings.debanding_mode == TonemapSettings::DEBANDING_MODE_8_BIT ? TONEMAP_MOBILE_FLAG_USE_8_BIT_DEBANDING : 0;
	spec_constant |= p_settings.debanding_mode == TonemapSettings::DEBANDING_MODE_10_BIT ? TONEMAP_MOBILE_FLAG_USE_10_BIT_DEBANDING : 0;
	spec_constant |= p_settings.convert_to_srgb ? TONEMAP_MOBILE_FLAG_CONVERT_TO_SRGB : 0;
	spec_constant |= p_settings.tonemap_mode == RSE::ENV_TONE_MAPPER_LINEAR ? TONEMAP_MOBILE_FLAG_TONEMAPPER_LINEAR : 0;
	spec_constant |= p_settings.tonemap_mode == RSE::ENV_TONE_MAPPER_REINHARD ? TONEMAP_MOBILE_FLAG_TONEMAPPER_REINHARD : 0;
	spec_constant |= p_settings.tonemap_mode == RSE::ENV_TONE_MAPPER_FILMIC ? TONEMAP_MOBILE_FLAG_TONEMAPPER_FILMIC : 0;
	spec_constant |= p_settings.tonemap_mode == RSE::ENV_TONE_MAPPER_ACES ? TONEMAP_MOBILE_FLAG_TONEMAPPER_ACES : 0;
	spec_constant |= p_settings.tonemap_mode == RSE::ENV_TONE_MAPPER_AGX ? TONEMAP_MOBILE_FLAG_TONEMAPPER_AGX : 0;
	spec_constant |= p_settings.glow_mode == RSE::ENV_GLOW_BLEND_MODE_ADDITIVE ? TONEMAP_MOBILE_FLAG_GLOW_MODE_ADD : 0;
	spec_constant |= p_settings.glow_mode == RSE::ENV_GLOW_BLEND_MODE_SCREEN ? TONEMAP_MOBILE_FLAG_GLOW_MODE_SCREEN : 0;
	spec_constant |= p_settings.glow_mode == RSE::ENV_GLOW_BLEND_MODE_SOFTLIGHT ? TONEMAP_MOBILE_FLAG_GLOW_MODE_SOFTLIGHT : 0;
	spec_constant |= p_settings.glow_mode == RSE::ENV_GLOW_BLEND_MODE_REPLACE ? TONEMAP_MOBILE_FLAG_GLOW_MODE_REPLACE : 0;
	spec_constant |= p_settings.glow_mode == RSE::ENV_GLOW_BLEND_MODE_MIX ? TONEMAP_MOBILE_FLAG_GLOW_MODE_MIX : 0;
	const uint32_t fellow_bits = _fellow_mobile_bits(p_settings, true);
	spec_constant |= fellow_bits;
	if (p_settings.use_glow && p_settings.fellow_lens_dirt > 0.0f && p_settings.glow_map.is_valid() && p_settings.view_count == 1) {
		spec_constant |= TONEMAP_MOBILE_FLAG_FELLOW_LENS_DIRT; // additive lens dirt (decision 0111)
	}
	if (p_settings.use_auto_exposure && p_settings.exposure_texture.is_valid() && Fellow::exposure_mobile()) {
		spec_constant |= TONEMAP_MOBILE_FLAG_FELLOW_AUTO_EXPOSURE; // auto exposure (post/exposure/mobile, milestone 380)
	}
	if (p_settings.use_glow && p_settings.fellow_glow_levels) {
		// Forward+'s glow levels (post/mobile_glow, milestone 441, decision 0599).
		spec_constant |= TONEMAP_MOBILE_FLAG_FELLOW_GLOW_LEVELS;
		spec_constant |= p_settings.glow_use_bicubic_upscale ? TONEMAP_MOBILE_FLAG_FELLOW_GLOW_BICUBIC : 0;
		for (int i = 0; i < 7; i++) {
			tonemap_mobile.push_constant.fellow_glow_levels[i] = p_settings.glow_levels[i];
		}
		tonemap_mobile.push_constant.fellow_glow_texture_size[0] = p_settings.glow_texture_size.x;
		tonemap_mobile.push_constant.fellow_glow_texture_size[1] = p_settings.glow_texture_size.y;
	}

	int mode = p_settings.use_1d_color_correction ? TONEMAP_MOBILE_MODE_1D_LUT : TONEMAP_MOBILE_MODE_NORMAL;

	if (p_settings.view_count > 1) {
		// Use USE_MULTIVIEW versions
		mode += 4;
	}

	RID default_sampler = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	RID default_mipmap_sampler = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	RID nearest_sampler = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);

	RD::Uniform u_source_color(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ p_settings.bilinear_filtering ? default_sampler : nearest_sampler, p_source_color }));

	RD::Uniform u_glow_texture;
	u_glow_texture.uniform_type = RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_glow_texture.binding = 1;
	u_glow_texture.append_id(default_mipmap_sampler);
	u_glow_texture.append_id(p_settings.glow_texture);

	RD::Uniform u_glow_map;
	u_glow_map.uniform_type = RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_glow_map.binding = 2;
	u_glow_map.append_id(default_mipmap_sampler);
	u_glow_map.append_id(p_settings.glow_map);

	RD::Uniform u_color_correction_texture;
	u_color_correction_texture.uniform_type = RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_color_correction_texture.binding = 3;
	u_color_correction_texture.append_id(default_sampler);
	u_color_correction_texture.append_id(p_settings.color_correction_texture);

	RID shader = tonemap_mobile.shader.version_get_shader(tonemap_mobile.shader_version, mode);
	ERR_FAIL_COND(shader.is_null());

	// FellowEngine (milestone 379): the local exposure's, bloom's, flare's and shafts' textures (white when unused) and the
	// uniforms, on set 0 as the rest (tonemap_mobile.glsl).
	const bool fellow_local = (spec_constant & TONEMAP_MOBILE_FLAG_FELLOW_LOCAL_EXPOSURE) != 0;
	const bool fellow_grade = (spec_constant & TONEMAP_MOBILE_FLAG_FELLOW_GRADE) != 0;
	const bool fellow_bloom = fellow_grade && p_settings.fellow_bloom.is_valid() && p_settings.fellow_bloom_intensity > 0.0f;
	const bool fellow_flare = fellow_grade && p_settings.fellow_flare.is_valid() && p_settings.fellow_flare_intensity > 0.0f;
	const bool fellow_shafts = fellow_grade && p_settings.fellow_shafts.is_valid() && p_settings.fellow_shafts_intensity > 0.0f;
	const bool fellow_auto_exposure = (spec_constant & TONEMAP_MOBILE_FLAG_FELLOW_AUTO_EXPOSURE) != 0;
	_fellow_local_ubo(p_settings, spec_constant & (TONEMAP_MOBILE_FLAG_FELLOW_LOCAL_EXPOSURE | TONEMAP_MOBILE_FLAG_FELLOW_LENS_DIRT | TONEMAP_MOBILE_FLAG_FELLOW_GRADE | TONEMAP_MOBILE_FLAG_FELLOW_AUTO_EXPOSURE), fellow_grade);
	TextureStorage *texture_storage = TextureStorage::get_singleton();
	const RID white = texture_storage->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
	RD::Uniform u_local_grid(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 4, Vector<RID>({ default_sampler, fellow_local ? p_settings.fellow_local_grid : texture_storage->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE) }));
	RD::Uniform u_local_blurred(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 5, Vector<RID>({ default_sampler, fellow_local ? p_settings.fellow_local_blurred : white }));
	RD::Uniform u_local_params(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 6, Vector<RID>({ fellow_local_ubo }));
	RD::Uniform u_bloom(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 7, Vector<RID>({ default_sampler, fellow_bloom ? p_settings.fellow_bloom : white }));
	RD::Uniform u_flare(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 8, Vector<RID>({ default_sampler, fellow_flare ? p_settings.fellow_flare : white }));
	RD::Uniform u_shafts(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 9, Vector<RID>({ default_sampler, fellow_shafts ? p_settings.fellow_shafts : white }));
	RD::Uniform u_exposure(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 10, Vector<RID>({ default_sampler, fellow_auto_exposure ? p_settings.exposure_texture : white }));

	RD::DrawListID draw_list = RD::get_singleton()->draw_list_begin(p_dst_framebuffer);
	RD::get_singleton()->draw_list_bind_render_pipeline(draw_list, tonemap_mobile.pipelines[mode].get_render_pipeline(RD::INVALID_ID, RD::get_singleton()->framebuffer_get_format(p_dst_framebuffer), false, RD::get_singleton()->draw_list_get_current_pass(), spec_constant));
	RD::get_singleton()->draw_list_bind_uniform_set(draw_list, uniform_set_cache->get_cache(shader, 0, u_source_color, u_glow_texture, u_glow_map, u_color_correction_texture, u_local_grid, u_local_blurred, u_local_params, u_bloom, u_flare, u_shafts, u_exposure), 0);
	RD::get_singleton()->draw_list_set_push_constant(draw_list, &tonemap_mobile.push_constant, sizeof(TonemapPushConstantMobile));
	RD::get_singleton()->draw_list_draw(draw_list, false, 1u, 3u);
	RD::get_singleton()->draw_list_end();
}

void ToneMapper::tonemapper_subpass(RD::DrawListID p_subpass_draw_list, RID p_source_color, RD::FramebufferFormatID p_dst_format_id, const TonemapSettings &p_settings) {
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);
	MaterialStorage *material_storage = MaterialStorage::get_singleton();
	ERR_FAIL_NULL(material_storage);

	ERR_FAIL_COND_MSG(p_settings.use_glow, "Glow is not supported when using subpasses.");

	memset(&tonemap_mobile.push_constant, 0, sizeof(TonemapPushConstantMobile));

	tonemap_mobile.push_constant.bcs[0] = p_settings.brightness;
	tonemap_mobile.push_constant.bcs[1] = p_settings.contrast;
	tonemap_mobile.push_constant.bcs[2] = p_settings.saturation;

	tonemap_mobile.push_constant.src_pixel_size[0] = 1.0 / p_settings.texture_size.x;
	tonemap_mobile.push_constant.src_pixel_size[1] = 1.0 / p_settings.texture_size.y;
	tonemap_mobile.push_constant.glow_intensity = p_settings.glow_intensity;
	tonemap_mobile.push_constant.glow_map_strength = p_settings.glow_map_strength;

	tonemap_mobile.push_constant.exposure = p_settings.exposure;
	tonemap_mobile.push_constant.white = p_settings.white;
	tonemap_mobile.push_constant.luminance_multiplier = p_settings.luminance_multiplier;
	tonemap_mobile.push_constant.output_max_value = MAX(p_settings.max_value, 1.0f);

	tonemap_mobile.push_constant.tonemapper_params[0] = p_settings.tonemapper_params[0];
	tonemap_mobile.push_constant.tonemapper_params[1] = p_settings.tonemapper_params[1];
	tonemap_mobile.push_constant.tonemapper_params[2] = p_settings.tonemapper_params[2];
	tonemap_mobile.push_constant.tonemapper_params[3] = p_settings.tonemapper_params[3];

	uint32_t spec_constant = TONEMAP_MOBILE_ADRENO_BUG;
	spec_constant |= p_settings.use_bcs ? TONEMAP_MOBILE_FLAG_USE_BCS : 0;
	//spec_constant |= p_settings.use_glow ? TONEMAP_MOBILE_FLAG_USE_GLOW : 0;
	//spec_constant |= p_settings.glow_map_strength > 0.01 ? TONEMAP_MOBILE_FLAG_USE_GLOW_MAP : 0;
	spec_constant |= p_settings.use_color_correction ? TONEMAP_MOBILE_FLAG_USE_COLOR_CORRECTION : 0;
	//spec_constant |= p_settings.use_fxaa ? TONEMAP_MOBILE_FLAG_USE_FXAA : 0;
	spec_constant |= p_settings.debanding_mode == TonemapSettings::DEBANDING_MODE_8_BIT ? TONEMAP_MOBILE_FLAG_USE_8_BIT_DEBANDING : 0;
	spec_constant |= p_settings.convert_to_srgb ? TONEMAP_MOBILE_FLAG_CONVERT_TO_SRGB : 0;
	spec_constant |= p_settings.tonemap_mode == RSE::ENV_TONE_MAPPER_LINEAR ? TONEMAP_MOBILE_FLAG_TONEMAPPER_LINEAR : 0;
	spec_constant |= p_settings.tonemap_mode == RSE::ENV_TONE_MAPPER_REINHARD ? TONEMAP_MOBILE_FLAG_TONEMAPPER_REINHARD : 0;
	spec_constant |= p_settings.tonemap_mode == RSE::ENV_TONE_MAPPER_FILMIC ? TONEMAP_MOBILE_FLAG_TONEMAPPER_FILMIC : 0;
	spec_constant |= p_settings.tonemap_mode == RSE::ENV_TONE_MAPPER_ACES ? TONEMAP_MOBILE_FLAG_TONEMAPPER_ACES : 0;
	spec_constant |= p_settings.tonemap_mode == RSE::ENV_TONE_MAPPER_AGX ? TONEMAP_MOBILE_FLAG_TONEMAPPER_AGX : 0;
	//spec_constant |= p_settings.glow_mode == RSE::ENV_GLOW_BLEND_MODE_ADDITIVE ? TONEMAP_MOBILE_FLAG_GLOW_MODE_ADD : 0;
	//spec_constant |= p_settings.glow_mode == RSE::ENV_GLOW_BLEND_MODE_SCREEN ? TONEMAP_MOBILE_FLAG_GLOW_MODE_SCREEN : 0;
	//spec_constant |= p_settings.glow_mode == RSE::ENV_GLOW_BLEND_MODE_SOFTLIGHT ? TONEMAP_MOBILE_FLAG_GLOW_MODE_SOFTLIGHT : 0;
	//spec_constant |= p_settings.glow_mode == RSE::ENV_GLOW_BLEND_MODE_REPLACE ? TONEMAP_MOBILE_FLAG_GLOW_MODE_REPLACE : 0;
	//spec_constant |= p_settings.glow_mode == RSE::ENV_GLOW_BLEND_MODE_MIX ? TONEMAP_MOBILE_FLAG_GLOW_MODE_MIX : 0;
	spec_constant |= _fellow_mobile_bits(p_settings, false); // FellowEngine: vignette and film grain (milestone 379).

	int mode = p_settings.use_1d_color_correction ? TONEMAP_MOBILE_MODE_SUBPASS_1D_LUT : TONEMAP_MOBILE_MODE_SUBPASS;
	if (p_settings.view_count > 1) {
		// Use USE_MULTIVIEW versions
		mode += 4;
	}

	RID default_sampler = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	RID default_mipmap_sampler = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);

	RD::Uniform u_source_color;
	u_source_color.uniform_type = RD::UNIFORM_TYPE_INPUT_ATTACHMENT;
	u_source_color.binding = 0;
	u_source_color.append_id(p_source_color);

	RD::Uniform u_glow_texture;
	u_glow_texture.uniform_type = RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_glow_texture.binding = 1;
	u_glow_texture.append_id(default_mipmap_sampler);
	u_glow_texture.append_id(p_settings.glow_texture);

	RD::Uniform u_glow_map;
	u_glow_map.uniform_type = RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_glow_map.binding = 2;
	u_glow_map.append_id(default_mipmap_sampler);
	u_glow_map.append_id(p_settings.glow_map);

	RD::Uniform u_color_correction_texture;
	u_color_correction_texture.uniform_type = RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_color_correction_texture.binding = 3;
	u_color_correction_texture.append_id(default_sampler);
	u_color_correction_texture.append_id(p_settings.color_correction_texture);

	RID shader = tonemap_mobile.shader.version_get_shader(tonemap_mobile.shader_version, mode);
	ERR_FAIL_COND(shader.is_null());

	RD::get_singleton()->draw_list_bind_render_pipeline(p_subpass_draw_list, tonemap_mobile.pipelines[mode].get_render_pipeline(RD::INVALID_ID, p_dst_format_id, false, RD::get_singleton()->draw_list_get_current_pass(), spec_constant));
	RD::get_singleton()->draw_list_bind_uniform_set(p_subpass_draw_list, uniform_set_cache->get_cache(shader, 0, u_source_color, u_glow_texture, u_glow_map, u_color_correction_texture), 0);
	RD::get_singleton()->draw_list_set_push_constant(p_subpass_draw_list, &tonemap_mobile.push_constant, sizeof(TonemapPushConstantMobile));
	RD::get_singleton()->draw_list_draw(p_subpass_draw_list, false, 1u, 3u);
}

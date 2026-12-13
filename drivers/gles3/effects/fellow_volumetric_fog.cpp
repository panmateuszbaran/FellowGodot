/**************************************************************************/
/*  fellow_volumetric_fog.cpp                                             */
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

#include "fellow_volumetric_fog.h"

#ifdef GLES3_ENABLED

#include "core/math/math_funcs.h"
#include "drivers/gles3/storage/config.h"
#include "drivers/gles3/storage/texture_storage.h"
#include "servers/rendering/rendering_server_enums.h"

using namespace GLES3;

bool FellowVolumetricFog::_prepare() {
	if (ready || failed) {
		return ready;
	}
	if (!Config::get_singleton()->float_texture_supported) {
		failed = true; // (OpenGL ES without EXT_color_buffer_float: no float colour targets, no fog)
		return false;
	}
	shader.initialize(defines);
	shader_version = shader.version_create();
	// (compiled now, not at the first fog: the density pass's variants as a scene may use them)
	const FellowVolumetricFogShaderGLES3::ShaderVariant modes[3] = { FellowVolumetricFogShaderGLES3::MODE_DENSITY, FellowVolumetricFogShaderGLES3::MODE_FILTER, FellowVolumetricFogShaderGLES3::MODE_SCAN };
	for (const FellowVolumetricFogShaderGLES3::ShaderVariant mode : modes) {
		if (!shader.version_bind_shader(shader_version, mode)) {
			failed = true;
			return false;
		}
	}
	const uint64_t density_specs[2] = { FellowVolumetricFogShaderGLES3::USE_SHADOWS, FellowVolumetricFogShaderGLES3::USE_SHADOWS | FellowVolumetricFogShaderGLES3::USE_LIGHT_FUNCTION };
	for (const uint64_t spec : density_specs) {
		shader.version_bind_shader(shader_version, FellowVolumetricFogShaderGLES3::MODE_DENSITY, spec);
	}
	glUseProgram(0);
	glGenFramebuffers(1, &framebuffer);
	glGenBuffers(1, &screen_triangle);
	glBindBuffer(GL_ARRAY_BUFFER, screen_triangle);
	const float qv[6] = { -1.0f, -1.0f, 3.0f, -1.0f, -1.0f, 3.0f };
	glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 6, qv, GL_STATIC_DRAW);
	glGenVertexArrays(1, &screen_triangle_array);
	glBindVertexArray(screen_triangle_array);
	glVertexAttribPointer(RSE::ARRAY_VERTEX, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 2, nullptr);
	glEnableVertexAttribArray(RSE::ARRAY_VERTEX);
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	ready = true;
	return true;
}

bool FellowVolumetricFog::is_supported() {
	return _prepare();
}

void FellowVolumetricFog::_free() {
	if (textures[0]) {
		glDeleteTextures(2, textures);
		textures[0] = textures[1] = 0;
	}
	width = height = depth = columns = atlas_width = atlas_height = 0;
}

void FellowVolumetricFog::_allocate(int p_width, int p_height, int p_depth) {
	_free();
	width = p_width;
	height = p_height;
	depth = p_depth;
	// As square an atlas as the slices allow, within the largest texture.
	const int max_size = Config::get_singleton()->max_texture_size;
	columns = MAX(1, int(Math::ceil(Math::sqrt(float(depth) * float(height) / float(width)))));
	columns = MIN(columns, MAX(1, max_size / width));
	const int rows = (depth + columns - 1) / columns;
	atlas_width = columns * width;
	atlas_height = rows * height;
	glActiveTexture(GL_TEXTURE0);
	glGenTextures(2, textures);
	for (int i = 0; i < 2; i++) {
		glBindTexture(GL_TEXTURE_2D, textures[i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, atlas_width, atlas_height, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
	}
	glBindTexture(GL_TEXTURE_2D, 0);
}

bool FellowVolumetricFog::update(const Params &p) {
	if (!_prepare() || p.width <= 0 || p.height <= 0 || p.depth <= 0) {
		return false;
	}
	if (p.width != width || p.height != height || p.depth != depth) {
		_allocate(p.width, p.height, p.depth);
	}

	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_STENCIL_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glViewport(0, 0, atlas_width, atlas_height);
	glBindVertexArray(screen_triangle_array);

	int target = 0;
	auto attach = [&](int p_target) {
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, textures[p_target], 0);
	};
	auto common = [&](FellowVolumetricFogShaderGLES3::ShaderVariant p_mode, uint64_t p_spec, int p_axis_or_step) {
		shader.version_bind_shader(shader_version, p_mode, p_spec);
		shader.version_set_uniform(FellowVolumetricFogShaderGLES3::VOLUME, float(width), float(height), float(depth), float(columns), shader_version, p_mode, p_spec);
		shader.version_set_uniform(FellowVolumetricFogShaderGLES3::FOG, p.length, p.spread, p.density, p.anisotropy, shader_version, p_mode, p_spec);
		glUniform4i(shader.version_get_uniform(FellowVolumetricFogShaderGLES3::COUNTS, shader_version, p_mode, p_spec), p.light_count, p.light_function_light, p.samples, p_axis_or_step);
	};
	const bool positional = p.omni_count + p.spot_count > 0 && p.light_buffers[0] != 0 && p.light_buffers[1] != 0;
	const bool grid = p.grid_lights != 0 && p.grid != 0 && p.grid_values[7] > 0.0f; // (milestone 416)
	if (positional) {
		glBindBufferBase(GL_UNIFORM_BUFFER, p.light_buffer_bindings[0], p.light_buffers[0]);
		glBindBufferBase(GL_UNIFORM_BUFFER, p.light_buffer_bindings[1], p.light_buffers[1]);
	}
	if ((positional || grid) && p.projectors != 0) {
		glActiveTexture(GL_TEXTURE6);
		glBindTexture(GL_TEXTURE_2D_ARRAY, p.projectors);
	}
	if (grid) {
		glActiveTexture(GL_TEXTURE7);
		glBindTexture(GL_TEXTURE_2D, p.grid_lights);
		glActiveTexture(GL_TEXTURE8);
		glBindTexture(GL_TEXTURE_2D, p.grid);
	}

	// The froxels lit.
	{
		uint64_t spec = 0;
		if (p.shadow_atlas != 0 && p.shadow_buffer != 0) {
			spec |= FellowVolumetricFogShaderGLES3::USE_SHADOWS;
		}
		if (p.light_function_light >= 0 && p.light_functions != 0) {
			spec |= FellowVolumetricFogShaderGLES3::USE_LIGHT_FUNCTION;
		}
		if (p.radiance != 0 && p.ambient_inject > 0.0f && p.sky_contribution > 0.0f) {
			spec |= FellowVolumetricFogShaderGLES3::USE_SKY;
		}
		if (positional) {
			spec |= FellowVolumetricFogShaderGLES3::USE_POSITIONAL;
		}
		if (grid) {
			spec |= FellowVolumetricFogShaderGLES3::USE_GRID;
		}
		if ((positional || grid) && p.projectors != 0) {
			spec |= FellowVolumetricFogShaderGLES3::USE_PROJECTORS;
		}
		const FellowVolumetricFogShaderGLES3::ShaderVariant mode = FellowVolumetricFogShaderGLES3::MODE_DENSITY;
		common(mode, spec, 0);
		glUniform4i(shader.version_get_uniform(FellowVolumetricFogShaderGLES3::POSITIONAL, shader_version, mode, spec), p.omni_count, p.spot_count, 0, 0);
		if (grid) {
			shader.version_set_uniform(FellowVolumetricFogShaderGLES3::GRID_P, p.grid_values[0], p.grid_values[1], p.grid_values[2], p.grid_values[3], shader_version, mode, spec);
			shader.version_set_uniform(FellowVolumetricFogShaderGLES3::GRID_B, p.grid_values[4], p.grid_values[5], p.grid_values[6], p.grid_values[7], shader_version, mode, spec);
		}
		shader.version_set_uniform(FellowVolumetricFogShaderGLES3::FRUSTUM, p.near_size[0], p.near_size[1], p.far_size[0], p.far_size[1], shader_version, mode, spec);
		shader.version_set_uniform(FellowVolumetricFogShaderGLES3::SCATTERING, p.scattering[0], p.scattering[1], p.scattering[2], p.ambient_inject, shader_version, mode, spec);
		shader.version_set_uniform(FellowVolumetricFogShaderGLES3::EMISSION, p.emission[0], p.emission[1], p.emission[2], p.sky_contribution, shader_version, mode, spec);
		shader.version_set_uniform(FellowVolumetricFogShaderGLES3::AMBIENT, p.ambient[0], p.ambient[1], p.ambient[2], p.sky_lod, shader_version, mode, spec);
		glUniform4fv(shader.version_get_uniform(FellowVolumetricFogShaderGLES3::DIR_COLOR, shader_version, mode, spec), MAX_LIGHTS, &p.light_color[0][0]);
		glUniform4fv(shader.version_get_uniform(FellowVolumetricFogShaderGLES3::DIR_DIRECTION, shader_version, mode, spec), MAX_LIGHTS, &p.light_direction[0][0]);
		if (spec & FellowVolumetricFogShaderGLES3::USE_LIGHT_FUNCTION) {
			shader.version_set_uniform(FellowVolumetricFogShaderGLES3::LF_X, p.light_function[0][0], p.light_function[0][1], p.light_function[0][2], p.light_function[0][3], shader_version, mode, spec);
			shader.version_set_uniform(FellowVolumetricFogShaderGLES3::LF_Y, p.light_function[1][0], p.light_function[1][1], p.light_function[1][2], p.light_function[1][3], shader_version, mode, spec);
			shader.version_set_uniform(FellowVolumetricFogShaderGLES3::LF_PARAMS, p.light_function[2][0], p.light_function[2][1], p.light_function[2][2], p.light_function[2][3], shader_version, mode, spec);
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D_ARRAY, p.light_functions);
		}
		if (spec & FellowVolumetricFogShaderGLES3::USE_SKY) {
			glUniformMatrix4fv(shader.version_get_uniform(FellowVolumetricFogShaderGLES3::RADIANCE_XFORM, shader_version, mode, spec), 1, GL_FALSE, p.radiance_xform);
			glActiveTexture(GL_TEXTURE2);
			glBindTexture(GL_TEXTURE_CUBE_MAP, p.radiance);
		}
		if (spec & FellowVolumetricFogShaderGLES3::USE_SHADOWS) {
			glBindBufferBase(GL_UNIFORM_BUFFER, p.shadow_buffer_binding, p.shadow_buffer);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, p.shadow_atlas);
		}
		attach(target);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}

	// Milestone 413 (decision 0570): each omni or spot light whose shadow reaches the fog, added in a pass of its own
	// with its shadow's texture (the scene's light passes bind one at a time too).
	if (positional && p.positional_shadow_buffer != 0) {
		glBindBufferBase(GL_UNIFORM_BUFFER, p.positional_shadow_binding, p.positional_shadow_buffer);
		const FellowVolumetricFogShaderGLES3::ShaderVariant mode = FellowVolumetricFogShaderGLES3::MODE_LIGHT;
		for (const Params::ShadowedLight &light : p.shadowed) {
			uint64_t spec = light.spot ? FellowVolumetricFogShaderGLES3::LIGHT_SPOT : 0;
			if (p.projectors != 0) {
				spec |= FellowVolumetricFogShaderGLES3::USE_PROJECTORS;
			}
			common(mode, spec, 0);
			shader.version_set_uniform(FellowVolumetricFogShaderGLES3::FRUSTUM, p.near_size[0], p.near_size[1], p.far_size[0], p.far_size[1], shader_version, mode, spec);
			shader.version_set_uniform(FellowVolumetricFogShaderGLES3::SCATTERING, p.scattering[0], p.scattering[1], p.scattering[2], p.ambient_inject, shader_version, mode, spec);
			glUniform4i(shader.version_get_uniform(FellowVolumetricFogShaderGLES3::POSITIONAL, shader_version, mode, spec), p.omni_count, p.spot_count, light.index, light.shadow);
			glActiveTexture(light.spot ? GL_TEXTURE5 : GL_TEXTURE4);
			glBindTexture(light.spot ? GL_TEXTURE_2D : GL_TEXTURE_CUBE_MAP, light.texture);
			glActiveTexture(GL_TEXTURE3);
			glBindTexture(GL_TEXTURE_2D, textures[target]);
			attach(1 - target);
			glDrawArrays(GL_TRIANGLES, 0, 3);
			target = 1 - target;
		}
	}

	// Their Gaussian along x, then y.
	if (p.filter) {
		const FellowVolumetricFogShaderGLES3::ShaderVariant mode = FellowVolumetricFogShaderGLES3::MODE_FILTER;
		for (int axis = 0; axis < 2; axis++) {
			common(mode, 0, axis);
			glActiveTexture(GL_TEXTURE3);
			glBindTexture(GL_TEXTURE_2D, textures[target]);
			attach(1 - target);
			glDrawArrays(GL_TRIANGLES, 0, 3);
			target = 1 - target;
		}
	}

	// Integrated along depth: an inclusive scan, the first pass turning densities into each slice's own share.
	{
		const FellowVolumetricFogShaderGLES3::ShaderVariant mode = FellowVolumetricFogShaderGLES3::MODE_SCAN;
		bool first = true;
		for (int step = 1; first || step < depth; step *= 2) {
			common(mode, 0, first ? -step : step);
			glActiveTexture(GL_TEXTURE3);
			glBindTexture(GL_TEXTURE_2D, textures[target]);
			attach(1 - target);
			glDrawArrays(GL_TRIANGLES, 0, 3);
			target = 1 - target;
			first = false;
		}
	}
	result = target;

	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
	glBindVertexArray(0);
	glUseProgram(0);
	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
	for (int unit = 6; unit >= 0; unit--) {
		glActiveTexture(GL_TEXTURE0 + unit);
		glBindTexture(GL_TEXTURE_2D, 0);
		if (unit == 1 || unit == 6) {
			glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
		}
		if (unit == 2 || unit == 4) {
			glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
		}
	}
	return true;
}

FellowVolumetricFog::~FellowVolumetricFog() {
	_free();
	if (screen_triangle) {
		glDeleteBuffers(1, &screen_triangle);
		glDeleteVertexArrays(1, &screen_triangle_array);
	}
	if (framebuffer) {
		glDeleteFramebuffers(1, &framebuffer);
	}
	if (shader_version.is_valid()) {
		shader.version_free(shader_version);
	}
}

#endif // GLES3_ENABLED

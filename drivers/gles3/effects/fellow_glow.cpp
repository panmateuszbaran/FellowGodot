/**************************************************************************/
/*  fellow_glow.cpp                                                       */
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

#include "fellow_glow.h"

#ifdef GLES3_ENABLED

#include "drivers/gles3/storage/config.h"
#include "drivers/gles3/storage/utilities.h"
#include "servers/rendering/fellow_settings.h"

using namespace GLES3;

void FellowGlow::_free_textures() {
	if (!fbos.is_empty()) {
		glDeleteFramebuffers(fbos.size(), fbos.ptr());
		fbos.clear();
	}
	if (texture) {
		Utilities::get_singleton()->texture_free_data(texture);
		texture = 0;
	}
	if (temp) {
		Utilities::get_singleton()->texture_free_data(temp);
		temp = 0;
	}
	level_count = 0;
}

GLuint FellowGlow::process(GLuint p_scene, const Size2i &p_scene_size, const Params &p_params) {
	if (failed || p_scene == 0 || p_scene_size.x < 2 || p_scene_size.y < 2 || p_params.levels <= 0) {
		return 0;
	}
	if (shader_version.is_null()) {
		if (!Config::get_singleton()->float_texture_supported) {
			failed = true; // (OpenGL ES without EXT_color_buffer_float: no float colour targets)
			return 0;
		}
		shader.initialize(Fellow::compatibility_exact_srgb_define()); // (milestone 425: the scene's encoding)
		shader_version = shader.version_create();
		// (compiled now, the four, not at the first glow)
		const FellowGlowShaderGLES3::ShaderVariant modes[2] = { FellowGlowShaderGLES3::MODE_HORIZONTAL, FellowGlowShaderGLES3::MODE_VERTICAL };
		for (const FellowGlowShaderGLES3::ShaderVariant mode : modes) {
			if (!shader.version_bind_shader(shader_version, mode, 0) || !shader.version_bind_shader(shader_version, mode, FellowGlowShaderGLES3::FIRST_PASS)) {
				failed = true;
				return 0;
			}
		}
		glUseProgram(0);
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
	}

	// Level 0 at half the scene's size, each level half the one above (as Forward+'s blur texture and its mip levels).
	const Size2i level0 = Size2i(p_scene_size.x >> 1, p_scene_size.y >> 1).maxi(1);
	int levels_possible = 1;
	while (levels_possible < 7 && (level0.x >> levels_possible) >= 1 && (level0.y >> levels_possible) >= 1) {
		levels_possible++;
	}
	const int levels = MIN(p_params.levels, levels_possible);
	if (texture == 0 || level0 != size || level_count < levels) {
		_free_textures();
		size = level0;
		level_count = levels_possible;
		GLuint *textures[2] = { &texture, &temp };
		for (GLuint *t : textures) {
			glGenTextures(1, t);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, *t);
			uint64_t bytes = 0;
			for (int l = 0; l < level_count; l++) {
				const Size2i s = Size2i(size.x >> l, size.y >> l).maxi(1);
				glTexImage2D(GL_TEXTURE_2D, l, GL_RGBA16F, s.x, s.y, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
				bytes += uint64_t(s.x) * s.y * 8;
			}
			// (a level read alone: bilinear within it, textureLod's level exact)
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, level_count - 1);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glBindTexture(GL_TEXTURE_2D, 0);
			Utilities::get_singleton()->texture_allocated_data(*t, bytes, "FellowEngine glow levels");
		}
		fbos.resize(level_count * 2);
		glGenFramebuffers(fbos.size(), fbos.ptr());
		for (int l = 0; l < level_count; l++) {
			for (int k = 0; k < 2; k++) {
				glBindFramebuffer(GL_FRAMEBUFFER, fbos[l * 2 + k]);
				glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, k == 0 ? texture : temp, l);
				if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
					failed = true;
					_free_textures();
					return 0;
				}
			}
		}
	}

	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glActiveTexture(GL_TEXTURE0);
	glBindVertexArray(screen_triangle_array);
	for (int l = 0; l < levels; l++) {
		const Size2i dest = Size2i(size.x >> l, size.y >> l).maxi(1);
		const Size2i source = l == 0 ? p_scene_size : Size2i(size.x >> (l - 1), size.y >> (l - 1)).maxi(1);
		const uint64_t spec = l == 0 ? FellowGlowShaderGLES3::FIRST_PASS : 0;
		glViewport(0, 0, dest.x, dest.y);

		// Across the rows, into the temporary's level.
		FellowGlowShaderGLES3::ShaderVariant mode = FellowGlowShaderGLES3::MODE_HORIZONTAL;
		if (!shader.version_bind_shader(shader_version, mode, spec)) {
			return 0;
		}
		glBindFramebuffer(GL_FRAMEBUFFER, fbos[l * 2 + 1]);
		glBindTexture(GL_TEXTURE_2D, l == 0 ? p_scene : texture);
		shader.version_set_uniform(FellowGlowShaderGLES3::DEST_SIZE, float(dest.x), float(dest.y), shader_version, mode, spec);
		shader.version_set_uniform(FellowGlowShaderGLES3::SOURCE_SIZE, float(source.x), float(source.y), shader_version, mode, spec);
		shader.version_set_uniform(FellowGlowShaderGLES3::SOURCE_LOD, float(MAX(l - 1, 0)), shader_version, mode, spec);
		shader.version_set_uniform(FellowGlowShaderGLES3::LUMINANCE_MULTIPLIER, p_params.luminance_multiplier, shader_version, mode, spec);
		shader.version_set_uniform(FellowGlowShaderGLES3::LUMINANCE_CAP, p_params.luminance_cap, shader_version, mode, spec);
		glDrawArrays(GL_TRIANGLES, 0, 3);

		// Down the columns, into the level.
		mode = FellowGlowShaderGLES3::MODE_VERTICAL;
		if (!shader.version_bind_shader(shader_version, mode, spec)) {
			return 0;
		}
		glBindFramebuffer(GL_FRAMEBUFFER, fbos[l * 2]);
		glBindTexture(GL_TEXTURE_2D, temp);
		shader.version_set_uniform(FellowGlowShaderGLES3::DEST_SIZE, float(dest.x), float(dest.y), shader_version, mode, spec);
		shader.version_set_uniform(FellowGlowShaderGLES3::SOURCE_LOD, float(l), shader_version, mode, spec);
		shader.version_set_uniform(FellowGlowShaderGLES3::LUMINANCE_CAP, p_params.luminance_cap, shader_version, mode, spec);
		shader.version_set_uniform(FellowGlowShaderGLES3::STRENGTH, p_params.strength, shader_version, mode, spec);
		shader.version_set_uniform(FellowGlowShaderGLES3::HDR_THRESHOLD, p_params.hdr_threshold, shader_version, mode, spec);
		shader.version_set_uniform(FellowGlowShaderGLES3::HDR_SCALE, p_params.hdr_scale, shader_version, mode, spec);
		shader.version_set_uniform(FellowGlowShaderGLES3::BLOOM, p_params.bloom, shader_version, mode, spec);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}
	glBindVertexArray(0);
	glBindTexture(GL_TEXTURE_2D, 0);
	glUseProgram(0);
	return texture;
}

FellowGlow::~FellowGlow() {
	if (screen_triangle) {
		glDeleteBuffers(1, &screen_triangle);
		glDeleteVertexArrays(1, &screen_triangle_array);
	}
	_free_textures();
	if (shader_version.is_valid()) {
		shader.version_free(shader_version);
	}
}

#endif // GLES3_ENABLED

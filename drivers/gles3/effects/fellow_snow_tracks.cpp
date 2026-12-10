/**************************************************************************/
/*  fellow_snow_tracks.cpp                                                */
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

#include "fellow_snow_tracks.h"

#ifdef GLES3_ENABLED

#include "core/math/math_funcs.h"
#include "drivers/gles3/storage/config.h"
#include "drivers/gles3/storage/texture_storage.h"

using namespace GLES3;

void FellowSnowTracks::_free_textures() {
	if (textures[0]) {
		glDeleteFramebuffers(2, framebuffers);
		glDeleteTextures(2, textures);
	}
	framebuffers[0] = framebuffers[1] = textures[0] = textures[1] = 0;
	size = 0;
}

bool FellowSnowTracks::prepare(int p_size) {
	if (failed) {
		return false;
	}
	if (!Config::get_singleton()->float_texture_supported) {
		failed = true; // (OpenGL ES without EXT_color_buffer_float: no float colour targets)
		return false;
	}
	if (!shader_ready) {
		shader.initialize();
		shader_version = shader.version_create();
		// (compiled now, not at the first footprint)
		if (!shader.version_bind_shader(shader_version, FellowSnowTracksShaderGLES3::MODE_DEFAULT)) {
			failed = true;
			return false;
		}
		glUseProgram(0);
		glGenSamplers(1, &occlusion_sampler);
		glSamplerParameteri(occlusion_sampler, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glSamplerParameteri(occlusion_sampler, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glSamplerParameteri(occlusion_sampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glSamplerParameteri(occlusion_sampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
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
		shader_ready = true;
	}
	if (size == p_size) {
		return true;
	}
	_free_textures();
	// Cleared (fresh snow), linear and wrapping for the scene's lookups.
	Vector<uint16_t> zeros;
	zeros.resize(p_size * p_size);
	zeros.fill(0);
	glGenTextures(2, textures);
	glGenFramebuffers(2, framebuffers);
	for (int i = 0; i < 2; i++) {
		glBindTexture(GL_TEXTURE_2D, textures[i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, p_size, p_size, 0, GL_RED, GL_HALF_FLOAT, zeros.ptr());
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffers[i]);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, textures[i], 0);
		if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
			failed = true;
		}
	}
	glBindTexture(GL_TEXTURE_2D, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
	if (failed) {
		_free_textures();
		return false;
	}
	size = p_size;
	cell = 0.0f;
	current = 0;
	return true;
}

void FellowSnowTracks::update(const Frame &p_frame, const float *p_stamps, int p_count, GLuint p_occlusion) {
	if (size <= 0 || p_frame.size != size) {
		return;
	}
	if (cell != p_frame.cell) {
		// A new window (or its cells resized: other places): every texel starts as fresh snow.
		cell = p_frame.cell;
		prev_origin[0] = p_frame.origin[0] + size; // (no texel's cell matches: all reset)
		prev_origin[1] = p_frame.origin[1];
	}
	const bool moved = prev_origin[0] != p_frame.origin[0] || prev_origin[1] != p_frame.origin[1];
	if (!moved && p_count <= 0 && p_frame.refill <= 0.0f) {
		return;
	}
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_STENCIL_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	if (!shader.version_bind_shader(shader_version, FellowSnowTracksShaderGLES3::MODE_DEFAULT)) {
		return;
	}
	const RID v = shader_version;
	const FellowSnowTracksShaderGLES3::ShaderVariant mode = FellowSnowTracksShaderGLES3::MODE_DEFAULT;
	const int stamps_location = shader.version_get_uniform(FellowSnowTracksShaderGLES3::STAMPS, v, mode);
	shader.version_set_uniform(FellowSnowTracksShaderGLES3::ORIGIN, Size2i(p_frame.origin[0], p_frame.origin[1]), v, mode);
	shader.version_set_uniform(FellowSnowTracksShaderGLES3::SIZE, int32_t(size), v, mode);
	shader.version_set_uniform(FellowSnowTracksShaderGLES3::CELL, cell, v, mode);
	const bool occ = p_occlusion != 0 && p_frame.occlusion[2] > 0.0f && p_frame.occlusion[3] > 0.0f;
	shader.version_set_uniform(FellowSnowTracksShaderGLES3::OCC_ORIGIN, p_frame.occlusion[0], p_frame.occlusion[1], v, mode);
	shader.version_set_uniform(FellowSnowTracksShaderGLES3::OCC_INV, p_frame.occlusion[2], p_frame.occlusion[3], v, mode);
	shader.version_set_uniform(FellowSnowTracksShaderGLES3::OCC_HEIGHT, p_frame.occlusion[4], p_frame.occlusion[5], v, mode);
	shader.version_set_uniform(FellowSnowTracksShaderGLES3::OCC_ENABLED, occ ? 1.0f : 0.0f, v, mode);
	glActiveTexture(GL_TEXTURE1);
	if (occ) {
		glBindTexture(GL_TEXTURE_2D, p_occlusion);
	} else {
		TextureStorage *ts = TextureStorage::get_singleton();
		Texture *black = ts->get_texture(ts->texture_gl_get_default(DEFAULT_GL_TEXTURE_BLACK));
		glBindTexture(GL_TEXTURE_2D, black ? black->tex_id : 0);
	}
	glBindSampler(1, occlusion_sampler);
	glViewport(0, 0, size, size);
	glBindVertexArray(screen_triangle_array);
	// The first pass moves the window and fills the tracks back; each a batch of stamps.
	int from = 0;
	do {
		const int count = MIN(MAX(p_count - from, 0), MAX_STAMPS);
		const int to = 1 - current;
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffers[to]);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, textures[current]);
		shader.version_set_uniform(FellowSnowTracksShaderGLES3::PREV_ORIGIN, Size2i(prev_origin[0], prev_origin[1]), v, mode);
		shader.version_set_uniform(FellowSnowTracksShaderGLES3::REFILL, from == 0 ? p_frame.refill : 0.0f, v, mode);
		shader.version_set_uniform(FellowSnowTracksShaderGLES3::STAMP_COUNT, int32_t(count), v, mode);
		if (stamps_location >= 0 && count > 0) {
			glUniform4fv(stamps_location, count * 2, p_stamps + from * 8);
		}
		glDrawArrays(GL_TRIANGLES, 0, 3);
		current = to;
		prev_origin[0] = p_frame.origin[0];
		prev_origin[1] = p_frame.origin[1];
		from += MAX_STAMPS;
	} while (from < p_count);
	glBindVertexArray(0);
	glUseProgram(0);
	glBindSampler(1, 0);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, 0);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
}

FellowSnowTracks::~FellowSnowTracks() {
	_free_textures();
	if (screen_triangle) {
		glDeleteBuffers(1, &screen_triangle);
		glDeleteVertexArrays(1, &screen_triangle_array);
	}
	if (occlusion_sampler) {
		glDeleteSamplers(1, &occlusion_sampler);
	}
	if (shader_version.is_valid()) {
		shader.version_free(shader_version);
	}
}

#endif // GLES3_ENABLED

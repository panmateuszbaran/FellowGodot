/**************************************************************************/
/*  fellow_trample.cpp                                                    */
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

#include "fellow_trample.h"

#ifdef GLES3_ENABLED

#include "core/math/math_funcs.h"
#include "drivers/gles3/storage/config.h"
#include "drivers/gles3/storage/texture_storage.h"

using namespace GLES3;

bool FellowTrample::prepare() {
	if (ready || failed) {
		return ready;
	}
	if (!Config::get_singleton()->float_texture_supported) {
		failed = true; // (OpenGL ES without EXT_color_buffer_float: no float colour targets)
		return false;
	}
	Vector<float> zeros;
	zeros.resize(SIZE * SIZE * 4);
	zeros.fill(0.0f);
	glGenTextures(2, textures);
	glGenFramebuffers(2, framebuffers);
	for (int i = 0; i < 2; i++) {
		glBindTexture(GL_TEXTURE_2D, textures[i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, SIZE, SIZE, 0, GL_RGBA, GL_FLOAT, zeros.ptr());
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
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
		glDeleteFramebuffers(2, framebuffers);
		glDeleteTextures(2, textures);
		framebuffers[0] = framebuffers[1] = textures[0] = textures[1] = 0;
		return false;
	}

	shader.initialize();
	shader_version = shader.version_create();
	// (compiled now, not at the first footprint)
	if (!shader.version_bind_shader(shader_version, FellowTrampleShaderGLES3::MODE_DEFAULT)) {
		failed = true;
		return false;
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
	ready = true;
	return true;
}

void FellowTrample::stamp(const float *p_stamps, int p_count, float p_cell, float p_now, float p_recovery) {
	if (!ready || p_count <= 0) {
		return;
	}
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_STENCIL_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	if (!shader.version_bind_shader(shader_version, FellowTrampleShaderGLES3::MODE_DEFAULT)) {
		return;
	}
	const int stamps_location = shader.version_get_uniform(FellowTrampleShaderGLES3::STAMPS, shader_version, FellowTrampleShaderGLES3::MODE_DEFAULT);
	glViewport(0, 0, SIZE, SIZE);
	glBindVertexArray(screen_triangle_array);
	for (int from = 0; from < p_count; from += MAX_STAMPS) {
		const int count = MIN(p_count - from, MAX_STAMPS);
		const float *stamps = p_stamps + from * 8;
		// The cells the stamps reach (as the kernel's dispatch region).
		float lo[2] = { 1e30f, 1e30f };
		for (int i = 0; i < count; i++) {
			const float *s = stamps + i * 8;
			for (int k = 0; k < 2; k++) {
				lo[k] = MIN(lo[k], MIN(s[k], s[2 + k]) - s[4]);
			}
		}
		const Size2i region_lo(int32_t(Math::floor(lo[0] / p_cell)), int32_t(Math::floor(lo[1] / p_cell)));
		const int to = 1 - current;
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffers[to]);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, textures[current]);
		shader.version_set_uniform(FellowTrampleShaderGLES3::REGION_LO, region_lo, shader_version, FellowTrampleShaderGLES3::MODE_DEFAULT);
		shader.version_set_uniform(FellowTrampleShaderGLES3::STAMP_COUNT, int32_t(count), shader_version, FellowTrampleShaderGLES3::MODE_DEFAULT);
		shader.version_set_uniform(FellowTrampleShaderGLES3::CELL, p_cell, shader_version, FellowTrampleShaderGLES3::MODE_DEFAULT);
		shader.version_set_uniform(FellowTrampleShaderGLES3::NOW, p_now, shader_version, FellowTrampleShaderGLES3::MODE_DEFAULT);
		shader.version_set_uniform(FellowTrampleShaderGLES3::RECOVERY, p_recovery, shader_version, FellowTrampleShaderGLES3::MODE_DEFAULT);
		if (stamps_location >= 0) {
			glUniform4fv(stamps_location, count * 2, stamps);
		}
		glDrawArrays(GL_TRIANGLES, 0, 3);
		current = to;
	}
	glBindVertexArray(0);
	glUseProgram(0);
	glBindTexture(GL_TEXTURE_2D, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
}

FellowTrample::~FellowTrample() {
	if (screen_triangle) {
		glDeleteBuffers(1, &screen_triangle);
		glDeleteVertexArrays(1, &screen_triangle_array);
	}
	if (textures[0]) {
		glDeleteFramebuffers(2, framebuffers);
		glDeleteTextures(2, textures);
	}
	if (shader_version.is_valid()) {
		shader.version_free(shader_version);
	}
}

#endif // GLES3_ENABLED

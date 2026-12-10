/**************************************************************************/
/*  fellow_ripples.cpp                                                    */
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

#include "fellow_ripples.h"

#ifdef GLES3_ENABLED

#include "core/math/math_funcs.h"
#include "drivers/gles3/storage/config.h"
#include "drivers/gles3/storage/texture_storage.h"

using namespace GLES3;

// fellow_rain.glsl's hash, in single precision as the kernel computes it.
static float fellow_ripple_hash(float p_x, float p_y, float p_z) {
	float p[3] = { p_x * 0.1031f, p_y * 0.1030f, p_z * 0.0973f };
	for (int i = 0; i < 3; i++) {
		p[i] = p[i] - Math::floor(p[i]);
	}
	const float d = p[0] * (p[1] + 33.33f) + p[1] * (p[0] + 33.33f) + p[2] * (p[2] + 33.33f);
	for (int i = 0; i < 3; i++) {
		p[i] += d;
	}
	const float v = (p[0] + p[1]) * p[2];
	return v - Math::floor(v);
}

bool FellowRipples::prepare() {
	if (ready || failed) {
		return ready;
	}
	if (!Config::get_singleton()->float_texture_supported) {
		failed = true; // (OpenGL ES without EXT_color_buffer_float: no float colour targets)
		return false;
	}
	int levels = 0;
	for (int s = SIZE; s > 0; s >>= 1) {
		levels++;
	}
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	for (int l = 0; l < levels; l++) {
		const int s = MAX(SIZE >> l, 1);
		glTexImage2D(GL_TEXTURE_2D, l, GL_RGBA16F, s, s, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
	}
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, levels - 1);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glGenFramebuffers(1, &framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
		failed = true;
	}
	glBindTexture(GL_TEXTURE_2D, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
	if (failed) {
		glDeleteFramebuffers(1, &framebuffer);
		glDeleteTextures(1, &texture);
		framebuffer = texture = 0;
		return false;
	}

	shader.initialize();
	shader_version = shader.version_create();
	// (compiled now, not at the first drop)
	if (!shader.version_bind_shader(shader_version, FellowRipplesShaderGLES3::MODE_DEFAULT)) {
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

void FellowRipples::update(float p_time, float p_rain, float p_tile) {
	if (!ready) {
		return;
	}
	// The kernel's shared values: each cell's drop this frame (x: its age, y: 1 if one fell, zw: its position's
	// hashes) and each layer's shift.
	const float LIFE = 0.55f;
	float drops[3 * CELLS * CELLS][4];
	for (int li = 0; li < 3 * CELLS * CELLS; li++) {
		const int layer = li / (CELLS * CELLS);
		const int k = li % (CELLS * CELLS);
		const float idx = float(k % CELLS);
		const float idy = float(k / CELLS);
		const float idz = float(layer);
		const float period = 0.8f + 0.6f * fellow_ripple_hash(idx, idy, idz + 11.0f);
		const float tp = p_time + fellow_ripple_hash(idx, idy, idz + 23.0f) * period;
		const float n = Math::floor(tp / period);
		const float age = tp - n * period;
		const bool fell = !(age > LIFE || fellow_ripple_hash(idx + n * 1.37f, idy + n * 0.71f, idz + 41.0f) >= p_rain);
		drops[li][0] = age;
		drops[li][1] = fell ? 1.0f : 0.0f;
		drops[li][2] = fellow_ripple_hash(idx + n, idy, idz + 53.0f);
		drops[li][3] = fellow_ripple_hash(idx, idy + n, idz + 67.0f);
	}
	float shifts[3][4] = {};
	for (int layer = 0; layer < 3; layer++) {
		shifts[layer][0] = fellow_ripple_hash(float(layer), 1.7f, 3.1f);
		shifts[layer][1] = fellow_ripple_hash(float(layer), 5.3f, 7.9f);
	}

	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_STENCIL_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	if (!shader.version_bind_shader(shader_version, FellowRipplesShaderGLES3::MODE_DEFAULT)) {
		return;
	}
	shader.version_set_uniform(FellowRipplesShaderGLES3::RAIN, p_rain, shader_version, FellowRipplesShaderGLES3::MODE_DEFAULT);
	shader.version_set_uniform(FellowRipplesShaderGLES3::TILE, p_tile, shader_version, FellowRipplesShaderGLES3::MODE_DEFAULT);
	const int drops_location = shader.version_get_uniform(FellowRipplesShaderGLES3::DROPS, shader_version, FellowRipplesShaderGLES3::MODE_DEFAULT);
	if (drops_location >= 0) {
		glUniform4fv(drops_location, 3 * CELLS * CELLS, &drops[0][0]);
	}
	const int shifts_location = shader.version_get_uniform(FellowRipplesShaderGLES3::SHIFTS, shader_version, FellowRipplesShaderGLES3::MODE_DEFAULT);
	if (shifts_location >= 0) {
		glUniform4fv(shifts_location, 3, &shifts[0][0]);
	}
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glViewport(0, 0, SIZE, SIZE);
	glBindVertexArray(screen_triangle_array);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glBindVertexArray(0);
	glUseProgram(0);
	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, texture);
	glGenerateMipmap(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, 0);
}

FellowRipples::~FellowRipples() {
	if (screen_triangle) {
		glDeleteBuffers(1, &screen_triangle);
		glDeleteVertexArrays(1, &screen_triangle_array);
	}
	if (texture) {
		glDeleteFramebuffers(1, &framebuffer);
		glDeleteTextures(1, &texture);
	}
	if (shader_version.is_valid()) {
		shader.version_free(shader_version);
	}
}

#endif // GLES3_ENABLED

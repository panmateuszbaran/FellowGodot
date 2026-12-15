/**************************************************************************/
/*  fellow_linear_blend.cpp                                               */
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


#include "fellow_linear_blend.h"

#ifdef GLES3_ENABLED

#include "drivers/gles3/storage/config.h"
#include "drivers/gles3/storage/utilities.h"
#include "servers/rendering/fellow_settings.h"

using namespace GLES3;

bool FellowLinearBlend::begin(GLuint p_color, const Size2i &p_size, bool p_tonemapped, float p_luminance_multiplier) {
	if (failed || p_color == 0 || p_size.x <= 0 || p_size.y <= 0) {
		return false;
	}
	if (shader_version.is_null()) {
		if (!Config::get_singleton()->float_texture_supported) {
			failed = true; // (OpenGL ES without EXT_color_buffer_float: no float colour targets)
			return false;
		}
		shader.initialize(Fellow::compatibility_exact_srgb_define()); // (the scene shader's curve, milestone 425)
		shader_version = shader.version_create();
		// (compiled now, all four, not at the first frame with another tone mapping)
		const FellowLinearBlendShaderGLES3::ShaderVariant modes[4] = { FellowLinearBlendShaderGLES3::MODE_TO_LINEAR, FellowLinearBlendShaderGLES3::MODE_TO_LINEAR_TONEMAP, FellowLinearBlendShaderGLES3::MODE_RESOLVE, FellowLinearBlendShaderGLES3::MODE_RESOLVE_TONEMAP };
		for (const FellowLinearBlendShaderGLES3::ShaderVariant mode : modes) {
			if (!shader.version_bind_shader(shader_version, mode)) {
				failed = true;
				return false;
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
	if (textures[0] == 0 || p_size != size) {
		size = p_size;
		if (fbo == 0) {
			glGenFramebuffers(1, &fbo);
		}
		glBindFramebuffer(GL_FRAMEBUFFER, fbo);
		for (int i = 0; i < 2; i++) {
			if (textures[i] != 0) {
				Utilities::get_singleton()->texture_free_data(textures[i]);
			}
			glGenTextures(1, &textures[i]);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, textures[i]);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, size.x, size.y, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glBindTexture(GL_TEXTURE_2D, 0);
			Utilities::get_singleton()->texture_allocated_data(textures[i], size.x * size.y * 8, "FellowEngine linear blending");
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, textures[i], 0);
		}
		const GLenum buffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
		glDrawBuffers(2, buffers);
		if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
			failed = true;
			return false;
		}
	}
	const FellowLinearBlendShaderGLES3::ShaderVariant mode = p_tonemapped ? FellowLinearBlendShaderGLES3::MODE_TO_LINEAR_TONEMAP : FellowLinearBlendShaderGLES3::MODE_TO_LINEAR;
	if (!shader.version_bind_shader(shader_version, mode)) {
		return false;
	}
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glViewport(0, 0, size.x, size.y);
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glDisable(GL_STENCIL_TEST);
	glDisable(GL_SCISSOR_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	shader.version_set_uniform(FellowLinearBlendShaderGLES3::LUMINANCE_MULTIPLIER, p_luminance_multiplier, shader_version, mode);
	shader.version_set_uniform(FellowLinearBlendShaderGLES3::INV_LUMINANCE_MULTIPLIER, 1.0f / MAX(p_luminance_multiplier, 1e-6f), shader_version, mode);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, p_color);
	glBindVertexArray(screen_triangle_array);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glBindVertexArray(0);
	glBindTexture(GL_TEXTURE_2D, 0);
	glUseProgram(0);
	return true;
}

void FellowLinearBlend::resolve(bool p_tonemapped, float p_luminance_multiplier) {
	const FellowLinearBlendShaderGLES3::ShaderVariant mode = p_tonemapped ? FellowLinearBlendShaderGLES3::MODE_RESOLVE_TONEMAP : FellowLinearBlendShaderGLES3::MODE_RESOLVE;
	if (!shader.version_bind_shader(shader_version, mode)) {
		return;
	}
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glDisable(GL_STENCIL_TEST);
	glDisable(GL_SCISSOR_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	shader.version_set_uniform(FellowLinearBlendShaderGLES3::LUMINANCE_MULTIPLIER, p_luminance_multiplier, shader_version, mode);
	shader.version_set_uniform(FellowLinearBlendShaderGLES3::INV_LUMINANCE_MULTIPLIER, 1.0f / MAX(p_luminance_multiplier, 1e-6f), shader_version, mode);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, textures[1]);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, textures[0]);
	glBindVertexArray(screen_triangle_array);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glBindVertexArray(0);
	glBindTexture(GL_TEXTURE_2D, 0);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, 0);
	glActiveTexture(GL_TEXTURE0);
	glUseProgram(0);
}

FellowLinearBlend::~FellowLinearBlend() {
	if (screen_triangle) {
		glDeleteBuffers(1, &screen_triangle);
		glDeleteVertexArrays(1, &screen_triangle_array);
	}
	if (fbo) {
		glDeleteFramebuffers(1, &fbo);
	}
	for (GLuint texture : textures) {
		if (texture) {
			Utilities::get_singleton()->texture_free_data(texture);
		}
	}
	if (shader_version.is_valid()) {
		shader.version_free(shader_version);
	}
}

#endif // GLES3_ENABLED

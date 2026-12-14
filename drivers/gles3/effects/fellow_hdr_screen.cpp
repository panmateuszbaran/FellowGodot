/**************************************************************************/
/*  fellow_hdr_screen.cpp                                                 */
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

#include "fellow_hdr_screen.h"

#ifdef GLES3_ENABLED

#include "drivers/gles3/storage/config.h"
#include "drivers/gles3/storage/utilities.h"
#include "servers/rendering/fellow_settings.h"

using namespace GLES3;

GLuint FellowHDRScreen::convert(GLuint p_source, const Size2i &p_size, bool p_tonemapped, float p_luminance_multiplier) {
	if (failed || p_source == 0 || p_size.x <= 0 || p_size.y <= 0) {
		return 0;
	}
	if (shader_version.is_null()) {
		if (!Config::get_singleton()->float_texture_supported) {
			failed = true; // (OpenGL ES without EXT_color_buffer_float: no float colour targets)
			return 0;
		}
		shader.initialize(String(Fellow::compatibility_linear_materials() ? "\n#define FELLOW_LINEAR_MATERIALS\n" : "") + Fellow::compatibility_exact_srgb_define()); // (milestone 421: left linear; 425: exact sRGB)
		shader_version = shader.version_create();
		// (compiled now, both, not at the first frame with the other)
		if (!shader.version_bind_shader(shader_version, FellowHdrScreenShaderGLES3::MODE_DEFAULT) || !shader.version_bind_shader(shader_version, FellowHdrScreenShaderGLES3::MODE_TONEMAP)) {
			failed = true;
			return 0;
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
	if (texture == 0 || p_size != size) {
		if (texture != 0) {
			Utilities::get_singleton()->texture_free_data(texture);
		}
		size = p_size;
		glGenTextures(1, &texture);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, size.x, size.y, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
		// (as stock's copy: read without filtering or mipmaps)
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBindTexture(GL_TEXTURE_2D, 0);
		Utilities::get_singleton()->texture_allocated_data(texture, size.x * size.y * 8, "FellowEngine HDR screen texture");
		if (fbo == 0) {
			glGenFramebuffers(1, &fbo);
		}
		glBindFramebuffer(GL_FRAMEBUFFER, fbo);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
		if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
			failed = true;
			return 0;
		}
	}
	const FellowHdrScreenShaderGLES3::ShaderVariant mode = p_tonemapped ? FellowHdrScreenShaderGLES3::MODE_TONEMAP : FellowHdrScreenShaderGLES3::MODE_DEFAULT;
	if (!shader.version_bind_shader(shader_version, mode)) {
		return 0;
	}
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glViewport(0, 0, size.x, size.y);
	shader.version_set_uniform(FellowHdrScreenShaderGLES3::LUMINANCE_MULTIPLIER, p_luminance_multiplier, shader_version, mode);
	shader.version_set_uniform(FellowHdrScreenShaderGLES3::INV_LUMINANCE_MULTIPLIER, 1.0f / MAX(p_luminance_multiplier, 1e-6f), shader_version, mode);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, p_source);
	glBindVertexArray(screen_triangle_array);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glBindVertexArray(0);
	glBindTexture(GL_TEXTURE_2D, 0);
	glUseProgram(0);
	return texture;
}

FellowHDRScreen::~FellowHDRScreen() {
	if (screen_triangle) {
		glDeleteBuffers(1, &screen_triangle);
		glDeleteVertexArrays(1, &screen_triangle_array);
	}
	if (fbo) {
		glDeleteFramebuffers(1, &fbo);
	}
	if (texture) {
		Utilities::get_singleton()->texture_free_data(texture);
	}
	if (shader_version.is_valid()) {
		shader.version_free(shader_version);
	}
}

#endif // GLES3_ENABLED

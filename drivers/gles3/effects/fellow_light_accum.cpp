/**************************************************************************/
/*  fellow_light_accum.cpp                                                */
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

#include "fellow_light_accum.h"

#ifdef GLES3_ENABLED

#include "drivers/gles3/storage/config.h"
#include "servers/rendering/fellow_settings.h"

using namespace GLES3;

bool FellowLightAccum::prepare(const Size2i &p_size) {
	if (failed) {
		return false;
	}
	if (shader_version.is_null()) {
		if (!Config::get_singleton()->float_texture_supported) {
			failed = true; // (OpenGL ES without EXT_color_buffer_float: no float colour targets)
			return false;
		}
		shader.initialize(Fellow::compatibility_exact_srgb_define()); // (milestone 425, decision 0583)
		shader_version = shader.version_create();
		// (compiled now, not at the first resolve)
		if (!shader.version_bind_shader(shader_version, FellowLightResolveShaderGLES3::MODE_DEFAULT) || !shader.version_bind_shader(shader_version, FellowLightResolveShaderGLES3::MODE_TONEMAP)) {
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
	}
	if (texture == 0 || p_size.x > size.x || p_size.y > size.y) {
		size = size.max(p_size);
		if (texture == 0) {
			glGenTextures(1, &texture);
		}
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, size.x, size.y, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBindTexture(GL_TEXTURE_2D, 0);
	}
	return true;
}

void FellowLightAccum::resolve(bool p_tonemap, float p_luminance_multiplier) {
	const FellowLightResolveShaderGLES3::ShaderVariant mode = p_tonemap ? FellowLightResolveShaderGLES3::MODE_TONEMAP : FellowLightResolveShaderGLES3::MODE_DEFAULT;
	if (!shader.version_bind_shader(shader_version, mode)) {
		return;
	}
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glDisable(GL_STENCIL_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE); // (the picture's alpha kept)
	shader.version_set_uniform(FellowLightResolveShaderGLES3::LUMINANCE_MULTIPLIER, p_luminance_multiplier, shader_version, mode);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, texture);
	glBindVertexArray(screen_triangle_array);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glBindVertexArray(0);
	glBindTexture(GL_TEXTURE_2D, 0);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glUseProgram(0);
}

FellowLightAccum::~FellowLightAccum() {
	if (screen_triangle) {
		glDeleteBuffers(1, &screen_triangle);
		glDeleteVertexArrays(1, &screen_triangle_array);
	}
	if (texture) {
		glDeleteTextures(1, &texture);
	}
	if (shader_version.is_valid()) {
		shader.version_free(shader_version);
	}
}

#endif // GLES3_ENABLED

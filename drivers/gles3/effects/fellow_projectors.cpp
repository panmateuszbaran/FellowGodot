/**************************************************************************/
/*  fellow_projectors.cpp                                                 */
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

#include "fellow_projectors.h"

#ifdef GLES3_ENABLED

#include "core/config/project_settings.h"
#include "core/math/math_funcs.h"
#include "drivers/gles3/storage/config.h"
#include "drivers/gles3/storage/texture_storage.h"
#include "servers/rendering/fellow_settings.h"

using namespace GLES3;

bool FellowProjectors::_prepare() {
	if (ready || failed) {
		return ready;
	}
	shader.initialize();
	shader_version = shader.version_create();
	// (compiled now, not at the first copy)
	if (!shader.version_bind_shader(shader_version, FellowProjectorsShaderGLES3::MODE_DEFAULT)) {
		failed = true;
		return false;
	}
	glUseProgram(0);

	glGenTextures(1, &texture);
	glGenFramebuffers(1, &framebuffer);
	// The sources are read through a sampler object (linear, clamped): their own filter state, which the renderer caches
	// per texture, is left as it is.
	glGenSamplers(1, &sampler);
	glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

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

void FellowProjectors::_allocate(int p_size, int p_layers) {
	size = p_size;
	layers = p_layers;
	levels = 0;
	for (int s = size; s > 0; s >>= 1) {
		levels++;
	}
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D_ARRAY, texture);
	for (int l = 0; l < levels; l++) {
		const int s = MAX(size >> l, 1);
		glTexImage3D(GL_TEXTURE_2D_ARRAY, l, GL_RGBA8, s, s, layers, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
	}
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, levels - 1);
	// u wraps (an omni light's panorama round the light); a spot light's picture is clamped by the scene shader.
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	_set_filter();
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
}

// rendering/textures/light_projectors/filter, as the RenderingDevice renderers' projector sampler.
void FellowProjectors::_set_filter() {
	const Config *config = Config::get_singleton();
	const int filter = GLOBAL_GET("rendering/textures/light_projectors/filter");
	GLenum pmin = GL_LINEAR_MIPMAP_LINEAR;
	GLenum pmag = GL_LINEAR;
	float anisotropy = 1.0f;
	switch (filter) {
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST: {
			pmin = GL_NEAREST;
			pmag = GL_NEAREST;
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR: {
			pmin = GL_LINEAR;
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS_ANISOTROPIC:
			anisotropy = config->anisotropic_level;
			[[fallthrough]];
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS: {
			pmin = config->use_nearest_mip_filter ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_LINEAR;
			pmag = GL_NEAREST;
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS_ANISOTROPIC:
			anisotropy = config->anisotropic_level;
			[[fallthrough]];
		default: {
			pmin = config->use_nearest_mip_filter ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR;
		} break;
	}
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, pmin);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, pmag);
	if (config->support_anisotropic_filter) {
		glTexParameterf(GL_TEXTURE_2D_ARRAY, _GL_TEXTURE_MAX_ANISOTROPY_EXT, MAX(anisotropy, 1.0f));
	}
}

void FellowProjectors::update(bool p_dynamic_copies) {
	TextureStorage *texture_storage = TextureStorage::get_singleton();
	const HashMap<RID, int> &textures = texture_storage->fellow_get_projector_textures();
	if (textures.is_empty() || !_prepare()) {
		return;
	}
	LocalVector<int> copies;
	if (version != texture_storage->fellow_get_projectors_version()) {
		// The set of projectors or one of them changed: the layers given out again (in the order the lights took them),
		// all copied.
		version = texture_storage->fellow_get_projectors_version();
		order.clear();
		layer_of.clear();
		int largest = 16;
		for (const KeyValue<RID, int> &E : textures) {
			layer_of.insert(E.key, int(order.size()));
			copies.push_back(int(order.size()));
			order.push_back(E.key);
			const Texture *t = texture_storage->get_texture(E.key);
			if (t) {
				largest = MAX(largest, MAX(t->width, t->height));
			}
		}
		int side = 16;
		while (side < largest && side < MAX_SIZE) {
			side <<= 1;
		}
		if (side != size || int(order.size()) != layers) {
			_allocate(side, int(order.size()));
		}
	} else if (p_dynamic_copies && Fellow::decal_atlas_dynamic_textures()) {
		// Decision 0471's ViewportTextures and AnimatedTextures (proxies), this view's picture.
		for (uint32_t i = 0; i < order.size(); i++) {
			const Texture *t = texture_storage->get_texture(order[i]); // (what a proxy points to)
			if (t && (texture_storage->fellow_is_proxy(order[i]) || t->is_render_target)) {
				copies.push_back(int(i));
			}
		}
	}
	if (copies.is_empty()) {
		return;
	}

	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_STENCIL_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	if (!shader.version_bind_shader(shader_version, FellowProjectorsShaderGLES3::MODE_DEFAULT)) {
		return;
	}
	const Texture *white = texture_storage->get_texture(texture_storage->texture_gl_get_default(DEFAULT_GL_TEXTURE_WHITE));
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glViewport(0, 0, size, size);
	glBindVertexArray(screen_triangle_array);
	glActiveTexture(GL_TEXTURE0);
	glBindSampler(0, sampler);
	for (const int layer : copies) {
		glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, texture, 0, layer);
		const Texture *t = texture_storage->get_texture(order[layer]);
		float taps = 1.0f;
		if (t && t->tex_id != 0 && t->target == GL_TEXTURE_2D) {
			glBindTexture(GL_TEXTURE_2D, t->tex_id);
			// A source larger than the layer averaged over taps x taps points of each layer texel (at most 4 x 4).
			const float ratio = float(MAX(t->width, t->height)) / float(size);
			taps = CLAMP(Math::ceil(ratio), 1.0f, 4.0f);
		} else {
			glBindTexture(GL_TEXTURE_2D, white ? white->tex_id : 0); // (not a 2D texture: the light as it is)
		}
		shader.version_set_uniform(FellowProjectorsShaderGLES3::PARAMS, 1.0f / float(size), taps, 0.0f, 0.0f, shader_version, FellowProjectorsShaderGLES3::MODE_DEFAULT);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}
	glBindSampler(0, 0);
	glBindVertexArray(0);
	glUseProgram(0);
	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
	glBindTexture(GL_TEXTURE_2D, 0);
	glBindTexture(GL_TEXTURE_2D_ARRAY, texture);
	glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
}

FellowProjectors::~FellowProjectors() {
	if (screen_triangle) {
		glDeleteBuffers(1, &screen_triangle);
		glDeleteVertexArrays(1, &screen_triangle_array);
	}
	if (texture) {
		glDeleteFramebuffers(1, &framebuffer);
		glDeleteTextures(1, &texture);
		glDeleteSamplers(1, &sampler);
	}
	if (shader_version.is_valid()) {
		shader.version_free(shader_version);
	}
}

#endif // GLES3_ENABLED

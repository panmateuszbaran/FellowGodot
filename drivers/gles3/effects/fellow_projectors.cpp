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
#include "drivers/gles3/rasterizer_util_gles3.h"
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
	if (!shader.version_bind_shader(shader_version, FellowProjectorsShaderGLES3::MODE_DEFAULT) || (area && !shader.version_bind_shader(shader_version, FellowProjectorsShaderGLES3::MODE_BLUR))) {
		failed = true;
		return false;
	}
	glUseProgram(0);

	glGenTextures(1, &texture);
	if (area) {
		glGenTextures(1, &raw);
	}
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

void FellowProjectors::_allocate(int p_width, int p_height, int p_layers) {
	width = p_width;
	height = p_height;
	layers = p_layers;
	levels = 0;
	for (int s = MAX(width, height); s > 0; s >>= 1) {
		levels++;
	}
	if (area) {
		levels = MIN(levels, AREA_MIPMAPS);
	}
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D_ARRAY, texture);
	for (int l = 0; l < levels; l++) {
		glTexImage3D(GL_TEXTURE_2D_ARRAY, l, srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, MAX(width >> l, 1), MAX(height >> l, 1), layers, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
	}
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, levels - 1);
	// A projector's u wraps (an omni light's panorama round the light; a spot light's picture is clamped by the scene
	// shader); an area texture is clamped, as the other renderers' sampler; a light function repeats both ways.
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, (area || decals) ? GL_CLAMP_TO_EDGE : GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, function ? GL_REPEAT : GL_CLAMP_TO_EDGE);
	_set_filter();
	if (area) {
		glBindTexture(GL_TEXTURE_2D_ARRAY, raw);
		for (int l = 0; l < levels; l++) {
			glTexImage3D(GL_TEXTURE_2D_ARRAY, l, GL_RGBA8, MAX(width >> l, 1), MAX(height >> l, 1), layers, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
		}
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BASE_LEVEL, 0);
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, levels - 1);
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
}

// rendering/textures/light_projectors/filter, as the RenderingDevice renderers' projector sampler; an area texture's
// trilinear, as theirs.
void FellowProjectors::_set_filter() {
	const Config *config = Config::get_singleton();
	// (Milestone 403: a decal's by rendering/textures/decals/filter, whose values are the same.)
	const int filter = (area || function) ? int(RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS) : int(decals ? GLOBAL_GET("rendering/textures/decals/filter") : GLOBAL_GET("rendering/textures/light_projectors/filter"));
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
			pmin = (config->use_nearest_mip_filter && !area && !function) ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR;
		} break;
	}
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, pmin);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, pmag);
	if (config->support_anisotropic_filter) {
		glTexParameterf(GL_TEXTURE_2D_ARRAY, _GL_TEXTURE_MAX_ANISOTROPY_EXT, MAX(anisotropy, 1.0f));
	}
}

float FellowProjectors::get_max_mipmap() const {
	// The area light atlas's: min(floor(log2(the place's shorter side)), its mipmaps) - 1.
	const int side = MAX(MIN(width, height), 1);
	return float(MIN(int(Math::floor(Math::log2(float(side)))), AREA_MIPMAPS)) - 1.0f;
}

// One texture into a layer's level 0 of p_target (the shader bound, the framebuffer and the screen triangle too).
void FellowProjectors::_copy(GLuint p_target, int p_layer, RID p_source, bool p_decode) {
	TextureStorage *texture_storage = TextureStorage::get_singleton();
	glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, p_target, 0, p_layer);
	glViewport(0, 0, width, height);
	const Texture *t = texture_storage->get_texture(p_source);
	float taps = 1.0f;
	glActiveTexture(GL_TEXTURE0);
	if (t && t->tex_id != 0 && t->target == GL_TEXTURE_2D) {
		glBindTexture(GL_TEXTURE_2D, t->tex_id);
		if (!area) {
			// A source larger than the layer averaged over taps x taps points of each layer texel (at most 4 x 4).
			const float ratio = float(MAX(t->width, t->height)) / float(width);
			taps = CLAMP(Math::ceil(ratio), 1.0f, 4.0f);
		}
	} else {
		const Texture *white = texture_storage->get_texture(texture_storage->texture_gl_get_default(DEFAULT_GL_TEXTURE_WHITE));
		glBindTexture(GL_TEXTURE_2D, white ? white->tex_id : 0); // (not a 2D texture: the light as it is)
	}
	shader.version_set_uniform(FellowProjectorsShaderGLES3::PARAMS, 1.0f / float(width), 1.0f / float(height), taps, p_decode ? 1.0f : 0.0f, shader_version, FellowProjectorsShaderGLES3::MODE_DEFAULT);
	glDrawArrays(GL_TRIANGLES, 0, 3);
}

// An area texture's layer's mip levels 1 and up, as the other renderers make them: the texture as stored blurred level by
// level (each a Gaussian of the level above at half its size, in the raw chain), each level then decoded to linear into
// the array (their copy into the atlas decodes it). A level is read through its texture's base and maximum levels set to
// it alone, while another is drawn.
void FellowProjectors::_blur(int p_layer) {
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D_ARRAY, raw);
	for (int l = 1; l < levels; l++) {
		const int w = MAX(width >> l, 1);
		const int h = MAX(height >> l, 1);
		glViewport(0, 0, w, h);
		// The raw chain's level l from its level l - 1.
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BASE_LEVEL, l - 1);
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, l - 1);
		glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, raw, l, p_layer);
		shader.version_set_uniform(FellowProjectorsShaderGLES3::PARAMS, 1.0f / float(w), 1.0f / float(h), float(p_layer), 0.0f, shader_version, FellowProjectorsShaderGLES3::MODE_BLUR);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		// The array's level l, that level decoded.
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BASE_LEVEL, l);
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, l);
		glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, texture, l, p_layer);
		shader.version_set_uniform(FellowProjectorsShaderGLES3::PARAMS, 1.0f / float(w), 1.0f / float(h), float(p_layer), 1.0f, shader_version, FellowProjectorsShaderGLES3::MODE_BLUR);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, levels - 1);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	glActiveTexture(GL_TEXTURE0);
}

// Whether the RenderingDevice renderers read a texture of this format through an sRGB view (decoded): the formats their
// texture storage gives one (RendererRD::TextureStorage::_get_rd_format()); others (L8, R8, RG8, the float formats) they
// read as stored.
static bool fellow_srgb_view_format(Image::Format p_format) {
	switch (p_format) {
		case Image::FORMAT_RGB8:
		case Image::FORMAT_RGBA8:
		case Image::FORMAT_DXT1:
		case Image::FORMAT_DXT3:
		case Image::FORMAT_DXT5:
		case Image::FORMAT_BPTC_RGBA:
		case Image::FORMAT_ETC2_RGB8:
		case Image::FORMAT_ETC2_RGBA8:
		case Image::FORMAT_ETC2_RGB8A1:
		case Image::FORMAT_ETC2_RA_AS_RG:
		case Image::FORMAT_DXT5_RA_AS_RG:
		case Image::FORMAT_ASTC_4x4:
		case Image::FORMAT_ASTC_8x8:
			return true;
		default:
			return false;
	}
}

// A texture's place in the area light atlas, each side: a power of two below 128 (the atlas's border), a multiple of it
// above.
static int fellow_area_place(int p_side) {
	const int border = 1 << (FellowProjectors::AREA_MIPMAPS - 1);
	if (p_side < border) {
		return int(Math::nearest_power_of_2_templated(uint32_t(MAX(p_side, 1))));
	}
	return int(Math::ceil(float(p_side) / float(border))) * border;
}

void FellowProjectors::update(bool p_dynamic_copies) {
	TextureStorage *texture_storage = TextureStorage::get_singleton();
	const FellowLightTextures &textures = texture_storage->fellow_get_light_textures(kind);
	if (textures.users.is_empty() || !_prepare()) {
		return;
	}
	LocalVector<int> copies;
	if (version != textures.version) {
		// The set of textures or one of them changed: the layers given out again (in the order the lights took them),
		// all copied.
		version = textures.version;
		order.clear();
		layer_of.clear();
		int w = 16;
		int h = 16;
		for (const KeyValue<RID, int> &E : textures.users) {
			layer_of.insert(E.key, int(order.size()));
			copies.push_back(int(order.size()));
			order.push_back(E.key);
			const Texture *t = texture_storage->get_texture(E.key);
			if (!t) {
				continue;
			}
			if (area) {
				w = MAX(w, fellow_area_place(t->width));
				h = MAX(h, fellow_area_place(t->height));
			} else if (function) {
				w = MAX(w, t->width); // (its own size)
				h = MAX(h, t->height);
			} else {
				w = MAX(w, MAX(t->width, t->height));
			}
		}
		if (area || function) {
			w = MIN(w, AREA_MAX_SIZE);
			h = MIN(h, AREA_MAX_SIZE);
		} else {
			int side = 16;
			while (side < w && side < (decals ? DECAL_MAX_SIZE : MAX_SIZE)) {
				side <<= 1;
			}
			w = h = side;
		}
		if (w != width || h != height || int(order.size()) != layers) {
			_allocate(w, h, int(order.size()));
		}
	} else if (p_dynamic_copies && (function || (area ? Fellow::area_light_atlas_dynamic_textures() : Fellow::decal_atlas_dynamic_textures()))) {
		// Decisions 0471's and 0472's ViewportTextures and AnimatedTextures (proxies), this view's picture.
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
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glBindVertexArray(screen_triangle_array);
	glBindSampler(0, sampler);
	if (!shader.version_bind_shader(shader_version, FellowProjectorsShaderGLES3::MODE_DEFAULT)) {
		glBindSampler(0, 0);
		glBindVertexArray(0);
		glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
		return;
	}
	if (srgb && RasterizerUtilGLES3::is_gles_over_gl()) {
		glEnable(GL_FRAMEBUFFER_SRGB); // (desktop OpenGL: the decoded texture encoded again into the sRGB array)
	}
	for (const int layer : copies) {
		if (area) {
			_copy(texture, layer, order[layer], true); // (level 0 decoded, as their copy through the sRGB view)
			_copy(raw, layer, order[layer], false);
		} else if (function) {
			// Decoded where the other renderers read it decoded, else as stored (encoded on writing, decoded on reading).
			const Texture *t = TextureStorage::get_singleton()->get_texture(order[layer]);
			_copy(texture, layer, order[layer], t && fellow_srgb_view_format(t->format));
		} else if (srgb) {
			_copy(texture, layer, order[layer], true); // (a decal's albedo or emission: their atlas's sRGB view decodes any)
		} else {
			_copy(texture, layer, order[layer], false);
		}
	}
	if (function) {
		// FellowEngine (milestone 411, decision 0568): a light function's mip levels as the other renderers read them —
		// the texture's own (Image's, averaged as stored), decoded where they decode it — where its size is the layer's:
		// glGenerateMipmap averages the decoded values (brighter: the shafts of a light function in the volumetric fog,
		// read from far levels, came out brighter than on Forward+). The other levels by glGenerateMipmap.
		_function_levels(copies);
	}
	if (srgb && RasterizerUtilGLES3::is_gles_over_gl()) {
		glDisable(GL_FRAMEBUFFER_SRGB);
	}
	glBindSampler(0, 0);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, 0);
	if (area) {
		if (shader.version_bind_shader(shader_version, FellowProjectorsShaderGLES3::MODE_BLUR)) {
			for (const int layer : copies) {
				_blur(layer);
			}
		}
	}
	glBindVertexArray(0);
	glUseProgram(0);
	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
	if (!area && !function) {
		glBindTexture(GL_TEXTURE_2D_ARRAY, texture);
		glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
		glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	}
}

void FellowProjectors::_function_levels(const LocalVector<int> &p_copies) {
	glBindTexture(GL_TEXTURE_2D_ARRAY, texture);
	glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	TextureStorage *texture_storage = TextureStorage::get_singleton();
	glActiveTexture(GL_TEXTURE0);
	for (const int layer : p_copies) {
		const Texture *t = texture_storage->get_texture(order[layer]);
		if (!t || t->tex_id == 0 || t->target != GL_TEXTURE_2D || t->mipmaps <= 1 || t->width != width || t->height != height) {
			continue;
		}
		glBindTexture(GL_TEXTURE_2D, t->tex_id);
		const bool decode = fellow_srgb_view_format(t->format);
		for (int l = 1; l < MIN(levels, t->mipmaps); l++) {
			const int w = MAX(width >> l, 1);
			const int h = MAX(height >> l, 1);
			glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, texture, l, layer);
			glViewport(0, 0, w, h);
			shader.version_set_uniform(FellowProjectorsShaderGLES3::PARAMS, 1.0f / float(w), 1.0f / float(h), 1.0f, decode ? 1.0f : 0.0f, shader_version, FellowProjectorsShaderGLES3::MODE_DEFAULT);
			shader.version_set_uniform(FellowProjectorsShaderGLES3::PARAMS2, float(l), 0.0f, 0.0f, 0.0f, shader_version, FellowProjectorsShaderGLES3::MODE_DEFAULT);
			glDrawArrays(GL_TRIANGLES, 0, 3);
		}
	}
	shader.version_set_uniform(FellowProjectorsShaderGLES3::PARAMS2, 0.0f, 0.0f, 0.0f, 0.0f, shader_version, FellowProjectorsShaderGLES3::MODE_DEFAULT);
	glBindTexture(GL_TEXTURE_2D, 0);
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
	if (raw) {
		glDeleteTextures(1, &raw);
	}
	if (shader_version.is_valid()) {
		shader.version_free(shader_version);
	}
}

#endif // GLES3_ENABLED

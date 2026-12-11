/**************************************************************************/
/*  fellow_water.cpp                                                      */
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

#include "fellow_water.h"

#ifdef GLES3_ENABLED

#include "core/math/math_funcs.h"
#include "drivers/gles3/storage/config.h"
#include "drivers/gles3/storage/texture_storage.h"
#include "servers/rendering/fellow_compatibility_water.h"

using namespace GLES3;

// FellowWater3D::PushConstant, as the node packs it.
struct FellowWaterParams {
	int32_t size;
	int32_t log2_size;
	int32_t cascades;
	int32_t fft_vertical;
	float lengths[4];
	float time_fraction;
	float repeat_period;
	float gravity;
	float choppiness;
	float foam_decay;
	float foam_threshold;
	float foam_gain;
	float caustic_depth0;
	float sun_direction[4];
	int32_t dst_size;
	int32_t pad[3];
};
static_assert(sizeof(FellowWaterParams) == FellowCompatibilityWater::PARAMS_SIZE);

bool FellowWater::_prepare() {
	if (ready || failed) {
		return ready;
	}
	if (!Config::get_singleton()->float_texture_supported) {
		failed = true; // (OpenGL ES without EXT_color_buffer_float: no float colour targets, the surface flat)
		return false;
	}
	shader.initialize();
	shader_version = shader.version_create();
	// (compiled now, not at the first wave)
	const FellowWaterShaderGLES3::ShaderVariant modes[4] = { FellowWaterShaderGLES3::MODE_EVOLVE, FellowWaterShaderGLES3::MODE_FFT, FellowWaterShaderGLES3::MODE_ASSEMBLE, FellowWaterShaderGLES3::MODE_CAUSTICS };
	for (const FellowWaterShaderGLES3::ShaderVariant mode : modes) {
		if (!shader.version_bind_shader(shader_version, mode)) {
			failed = true;
			return false;
		}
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

void FellowWater::_free(Node &r_node) {
	if (r_node.h0) {
		glDeleteTextures(1, &r_node.h0);
		glDeleteTextures(4, r_node.spectra);
		glDeleteTextures(2, r_node.foam);
	}
	r_node = Node();
}

void FellowWater::_allocate(Node &r_node, int p_size, int p_cascades) {
	_free(r_node);
	r_node.size = p_size;
	r_node.cascades = p_cascades;
	auto make = [&](GLuint &r_texture, GLenum p_internal, GLenum p_format, GLenum p_type) {
		glGenTextures(1, &r_texture);
		glBindTexture(GL_TEXTURE_2D_ARRAY, r_texture);
		glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, p_internal, p_size, p_size, p_cascades, 0, p_format, p_type, nullptr);
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BASE_LEVEL, 0);
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, 0);
	};
	glActiveTexture(GL_TEXTURE0);
	make(r_node.h0, GL_RGBA32F, GL_RGBA, GL_FLOAT);
	for (int i = 0; i < 4; i++) {
		make(r_node.spectra[i], GL_RGBA32F, GL_RGBA, GL_FLOAT);
	}
	for (int i = 0; i < 2; i++) {
		make(r_node.foam[i], GL_R16F, GL_RED, GL_HALF_FLOAT);
	}
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	// The foam starts from zero.
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	const float zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	for (int i = 0; i < 2; i++) {
		for (int layer = 0; layer < p_cascades; layer++) {
			_attach(1, &r_node.foam[i], 0, layer);
			glClearBufferfv(GL_COLOR, 0, zero);
		}
	}
	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
}

// p_count of p_textures' layer p_layer (level p_level) as the framebuffer's colour attachments, the rest detached.
void FellowWater::_attach(int p_count, const GLuint *p_textures, int p_level, int p_layer) {
	static const GLenum buffers[3] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2 };
	for (int i = 0; i < 3; i++) {
		if (i < p_count) {
			glFramebufferTextureLayer(GL_FRAMEBUFFER, buffers[i], p_textures[i], p_level, p_layer);
		} else {
			glFramebufferTexture2D(GL_FRAMEBUFFER, buffers[i], GL_TEXTURE_2D, 0, 0);
		}
	}
	glDrawBuffers(p_count, buffers);
}

void FellowWater::_run(Node &r_node, GLuint p_displacement, GLuint p_slopes, GLuint p_caustics, const uint8_t *p_params) {
	FellowWaterParams p;
	memcpy(&p, p_params, sizeof(p));
	const int n = r_node.size;
	const int cascades = r_node.cascades;
	int log2n = 0;
	while ((1 << log2n) < n) {
		log2n++;
	}
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_STENCIL_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glViewport(0, 0, n, n);
	glBindVertexArray(screen_triangle_array);
	FellowWaterShaderGLES3::ShaderVariant mode = FellowWaterShaderGLES3::MODE_EVOLVE;
	auto set_iparams = [&](int p_a, int p_b, int p_c, int p_d) {
		glUniform4i(shader.version_get_uniform(FellowWaterShaderGLES3::IPARAMS, shader_version, mode), p_a, p_b, p_c, p_d);
	};
	auto bind = [](int p_unit, GLuint p_texture) {
		glActiveTexture(GL_TEXTURE0 + p_unit);
		glBindTexture(GL_TEXTURE_2D_ARRAY, p_texture);
	};

	// The spectrum evolved: h(k, t) into the first pair.
	shader.version_bind_shader(shader_version, mode);
	bind(0, r_node.h0);
	for (int layer = 0; layer < cascades; layer++) {
		_attach(2, r_node.spectra, 0, layer);
		set_iparams(n, layer, 0, 0);
		shader.version_set_uniform(FellowWaterShaderGLES3::FPARAMS0, p.lengths[layer], p.time_fraction, p.repeat_period, p.gravity, shader_version, mode);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}

	// The inverse FFT: along the rows, then the columns, a Stockham stage a pass, between the two pairs.
	mode = FellowWaterShaderGLES3::MODE_FFT;
	shader.version_bind_shader(shader_version, mode);
	int src = 0;
	for (int vertical = 0; vertical < 2; vertical++) {
		for (int s = 0; s < log2n; s++) {
			bind(0, r_node.spectra[src]);
			bind(1, r_node.spectra[src + 1]);
			for (int layer = 0; layer < cascades; layer++) {
				_attach(2, r_node.spectra + (2 - src), 0, layer);
				set_iparams(n, layer, 1 << s, vertical);
				glDrawArrays(GL_TRIANGLES, 0, 3);
			}
			src = 2 - src;
		}
	}

	// The displacement, slopes and foam (the foam's last frame read, the next written).
	mode = FellowWaterShaderGLES3::MODE_ASSEMBLE;
	shader.version_bind_shader(shader_version, mode);
	bind(0, r_node.spectra[src]);
	bind(1, r_node.spectra[src + 1]);
	bind(2, r_node.foam[r_node.foam_current]);
	const GLuint outputs[3] = { p_displacement, p_slopes, r_node.foam[1 - r_node.foam_current] };
	for (int layer = 0; layer < cascades; layer++) {
		_attach(3, outputs, 0, layer);
		set_iparams(n, layer, 0, 0);
		shader.version_set_uniform(FellowWaterShaderGLES3::FPARAMS1, p.choppiness, p.foam_decay, p.foam_threshold, p.foam_gain, shader_version, mode);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}
	r_node.foam_current = 1 - r_node.foam_current;

	// The caustics, from the slopes.
	mode = FellowWaterShaderGLES3::MODE_CAUSTICS;
	shader.version_bind_shader(shader_version, mode);
	bind(0, p_slopes);
	for (int layer = 0; layer < cascades; layer++) {
		_attach(1, &p_caustics, 0, layer);
		set_iparams(n, layer, 0, 0);
		shader.version_set_uniform(FellowWaterShaderGLES3::FPARAMS0, p.lengths[layer], p.time_fraction, p.repeat_period, p.gravity, shader_version, mode);
		shader.version_set_uniform(FellowWaterShaderGLES3::FPARAMS2, p.caustic_depth0, 0.0f, 0.0f, 0.0f, shader_version, mode);
		shader.version_set_uniform(FellowWaterShaderGLES3::SUN, p.sun_direction[0], p.sun_direction[1], p.sun_direction[2], p.sun_direction[3], shader_version, mode);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}

	_attach(0, nullptr, 0, 0);
	glBindVertexArray(0);
	glUseProgram(0);
	glBindFramebuffer(GL_FRAMEBUFFER, TextureStorage::system_fbo);
	for (int unit = 2; unit >= 0; unit--) {
		bind(unit, 0);
	}
	// The mip levels: 2 x 2 means, as the kernels' downsampling.
	const GLuint mipmapped[3] = { p_displacement, p_slopes, p_caustics };
	for (const GLuint texture : mipmapped) {
		glBindTexture(GL_TEXTURE_2D_ARRAY, texture);
		glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
	}
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
}

bool FellowWater::update() {
	HashMap<ObjectID, FellowCompatibilityWater::Job> &jobs = FellowCompatibilityWater::get_jobs();
	// (the nodes gone)
	LocalVector<ObjectID> gone;
	for (const KeyValue<ObjectID, Node> &E : nodes) {
		if (!jobs.has(E.key)) {
			gone.push_back(E.key);
		}
	}
	for (const ObjectID &id : gone) {
		_free(nodes[id]);
		nodes.erase(id);
	}
	if (jobs.is_empty()) {
		return false;
	}
	TextureStorage *texture_storage = TextureStorage::get_singleton();
	bool drew = false;
	for (KeyValue<ObjectID, FellowCompatibilityWater::Job> &E : jobs) {
		const FellowCompatibilityWater::Job &job = E.value;
		const int n = job.size;
		if (n < 2 || (n & (n - 1)) != 0 || job.cascades < 1 || job.cascades > 4 || job.h0.size() != int64_t(n) * n * job.cascades * 16 || job.params.size() != FellowCompatibilityWater::PARAMS_SIZE) {
			continue;
		}
		Node *node = nodes.getptr(E.key);
		if (node && node->params_version == job.params_version && node->h0_version == job.h0_version) {
			continue;
		}
		const Texture *textures[3] = { texture_storage->get_texture(job.displacement), texture_storage->get_texture(job.slopes), texture_storage->get_texture(job.caustics) };
		bool valid = true;
		for (const Texture *t : textures) {
			valid = valid && t && t->tex_id != 0 && t->target == GL_TEXTURE_2D_ARRAY && t->width == n && t->layers >= job.cascades;
		}
		if (!valid || !_prepare()) {
			continue;
		}
		if (!node) {
			node = &nodes.insert(E.key, Node())->value;
		}
		if (node->size != n || node->cascades != job.cascades) {
			_allocate(*node, n, job.cascades);
			node->h0_version = 0;
		}
		if (node->h0_version != job.h0_version) {
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D_ARRAY, node->h0);
			glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, n, n, job.cascades, GL_RGBA, GL_FLOAT, job.h0.ptr());
			glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
			node->h0_version = job.h0_version;
		}
		_run(*node, textures[0]->tex_id, textures[1]->tex_id, textures[2]->tex_id, job.params.ptr());
		node->params_version = job.params_version;
		drew = true;
	}
	return drew;
}

FellowWater::~FellowWater() {
	for (KeyValue<ObjectID, Node> &E : nodes) {
		_free(E.value);
	}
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

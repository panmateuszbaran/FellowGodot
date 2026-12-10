/**************************************************************************/
/*  fellow_projectors.h                                                   */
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

#pragma once

#ifdef GLES3_ENABLED

#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"
#include "drivers/gles3/shaders/effects/fellow_projectors.glsl.gen.h"

namespace GLES3 {

// FellowEngine (milestone 399, decision 0556): omni and spot lights' projectors on the Compatibility renderer, which stock
// does not draw (it has no decal atlas). Each texture a light uses as its projector (an IES profile's FellowIESTexture, a
// ViewportTexture drawing a light function, any texture) gets a layer of one RGBA8 2D texture array with mip levels, of
// the largest projector's side (a power of two, 16 to 512); the scene shader reads an omni light's panorama by direction
// and a spot light's picture through its frustum, as the RenderingDevice renderers read their atlas. The layers are
// copied when the set of projectors or one of them changes; ViewportTextures and AnimatedTextures again every frame with
// rendering/fellow/decal_atlas/dynamic_textures (decision 0471). Made with the first projector a frame draws with
// rendering/fellow/lights/compatibility_projectors.
class FellowProjectors {
	FellowProjectorsShaderGLES3 shader;
	RID shader_version;
	GLuint texture = 0;
	GLuint framebuffer = 0;
	GLuint sampler = 0;
	GLuint screen_triangle = 0;
	GLuint screen_triangle_array = 0;
	int size = 0;
	int layers = 0;
	int levels = 0;
	uint64_t version = 0;
	HashMap<RID, int> layer_of;
	LocalVector<RID> order;
	bool ready = false;
	bool failed = false;

	bool _prepare();
	void _allocate(int p_size, int p_layers);
	void _set_filter();

public:
	static constexpr int MAX_SIZE = 512;

	// Brings the array up to the projectors TextureStorage counts, copying what changed (p_dynamic_copies: the proxies
	// too, a view's render). Leaves the GL state the scene renderer resets.
	void update(bool p_dynamic_copies);
	// A projector's layer (-1: none).
	int get_layer(RID p_texture) const {
		const int *l = layer_of.getptr(p_texture);
		return l ? *l : -1;
	}
	GLuint get_texture() const { return ready ? texture : 0; }

	~FellowProjectors();
};

} // namespace GLES3

#endif // GLES3_ENABLED

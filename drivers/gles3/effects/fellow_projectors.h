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
#include "drivers/gles3/storage/texture_storage.h"

namespace GLES3 {

// FellowEngine (milestone 399, decision 0556): omni and spot lights' projectors on the Compatibility renderer, which stock
// does not draw (it has no decal atlas). Each texture a light uses as its projector (an IES profile's FellowIESTexture, a
// ViewportTexture drawing a light function, any texture) gets a layer of one RGBA8 2D texture array with mip levels, of
// the largest projector's side (a power of two, 16 to 512); the scene shader reads an omni light's panorama by direction
// and a spot light's picture through its frustum, as the RenderingDevice renderers read their atlas. The layers are
// copied when the set of projectors or one of them changes; ViewportTextures and AnimatedTextures again every frame with
// rendering/fellow/decal_atlas/dynamic_textures (decision 0471). Made with the first projector a frame draws with
// rendering/fellow/lights/compatibility_projectors.
//
// Milestone 400 (decision 0557), with p_area: AreaLight3D's textures (no area light atlas either). A layer of the size
// the RenderingDevice renderers give the texture's place in their area light atlas (each side a power of two below 128,
// a multiple of 128 above; the largest texture's), with up to 8 mip levels made as theirs are: level 0 the texture
// decoded to linear, each further level a 7 x 7 Gaussian (their blur's weights) of the level above at half its size,
// from the texture as stored (their mip levels hold its stored values, level 0 its decoded ones). Copied again with
// rendering/fellow/area_light_atlas/dynamic_textures (decision 0472).
//
// Milestone 401 (decision 0558), FELLOW_LIGHT_FUNCTIONS: directional lights' light functions (FellowLightFunction3D) in
// an sRGB array of their size, read as the RenderingDevice renderers read the texture: through its sRGB view (decoded
// before filtering) where its format has one, as stored otherwise (L8, as a NoiseTexture2D's). The copy writes the
// decoded texture, or the stored values, and the write encodes them (OpenGL ES always encodes a write to an sRGB
// attachment; desktop OpenGL with GL_FRAMEBUFFER_SRGB, enabled for the copy): the read gives them back before filtering.
// Trilinear and repeating, mip levels by glGenerateMipmap; proxies copied again for each view.
//
// Milestone 403 (decision 0560), FELLOW_DECALS_SRGB and FELLOW_DECALS_LINEAR: decals' textures, as the RenderingDevice
// renderers' decal atlas holds them — albedo and emission read through its sRGB view (an sRGB array here, every
// texture copied decoded), normal and ORM as stored (an RGBA8 array); the largest's side as a power of two (16 to 1024),
// clamped, mip levels by glGenerateMipmap, filtered by rendering/textures/decals/filter; proxies copied again with
// rendering/fellow/decal_atlas/dynamic_textures.
class FellowProjectors {
	FellowProjectorsShaderGLES3 shader;
	RID shader_version;
	GLuint texture = 0;
	GLuint raw = 0; // (area textures: level 0 as stored, the first blur's source)
	GLuint framebuffer = 0;
	GLuint sampler = 0;
	GLuint screen_triangle = 0;
	GLuint screen_triangle_array = 0;
	TextureStorage::FellowLightTextureKind kind = TextureStorage::FELLOW_LIGHT_PROJECTORS;
	bool area = false;
	bool function = false;
	bool decals = false; // (milestone 403: either kind of decal texture)
	bool srgb = false; // (an sRGB array: light functions, decals' albedo and emission)
	int width = 0;
	int height = 0;
	int layers = 0;
	int levels = 0;
	uint64_t version = 0;
	HashMap<RID, int> layer_of;
	LocalVector<RID> order;
	bool ready = false;
	bool failed = false;

	bool _prepare();
	void _allocate(int p_width, int p_height, int p_layers);
	void _set_filter();
	void _copy(GLuint p_target, int p_layer, RID p_source, bool p_decode);
	void _function_levels(const LocalVector<int> &p_copies); // (milestone 411: a light function's own mip levels)
	void _blur(int p_layer);

public:
	static constexpr int MAX_SIZE = 512;
	static constexpr int AREA_MAX_SIZE = 1024;
	static constexpr int DECAL_MAX_SIZE = 1024;
	static constexpr int AREA_MIPMAPS = 8; // (the area light atlas's)

	// Brings the array up to the textures TextureStorage counts, copying what changed (p_dynamic_copies: the proxies
	// too, a view's render). Leaves the GL state the scene renderer resets.
	void update(bool p_dynamic_copies);
	// A texture's layer (-1: none).
	int get_layer(RID p_texture) const {
		const int *l = layer_of.getptr(p_texture);
		return l ? *l : -1;
	}
	// An area texture's highest mip level to read, as the other renderers work it out from its place's size.
	float get_max_mipmap() const;
	GLuint get_texture() const { return ready ? texture : 0; }

	explicit FellowProjectors(TextureStorage::FellowLightTextureKind p_kind) :
			kind(p_kind), area(p_kind == TextureStorage::FELLOW_LIGHT_AREA_TEXTURES), function(p_kind == TextureStorage::FELLOW_LIGHT_FUNCTIONS), decals(p_kind == TextureStorage::FELLOW_DECALS_SRGB || p_kind == TextureStorage::FELLOW_DECALS_LINEAR), srgb(p_kind == TextureStorage::FELLOW_LIGHT_FUNCTIONS || p_kind == TextureStorage::FELLOW_DECALS_SRGB) {}
	~FellowProjectors();
};

} // namespace GLES3

#endif // GLES3_ENABLED

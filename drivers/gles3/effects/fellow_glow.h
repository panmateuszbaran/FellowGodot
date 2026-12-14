/**************************************************************************/
/*  fellow_glow.h                                                         */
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

#include "core/math/vector2i.h"
#include "core/templates/local_vector.h"
#include "drivers/gles3/shaders/effects/fellow_glow.glsl.gen.h"

namespace GLES3 {

// FellowEngine (milestone 426, decision 0584): the environment's glow made as the other renderers make it
// (rendering/fellow/post/compatibility_glow). Stock's Compatibility glow is one dual-filtered blur of the scene's
// sRGB-encoded picture, added in that encoding with the screen blend whatever the environment asks. This makes
// Forward+'s levels: a half-size chain of half-float textures, each level a 9-tap Gaussian of the level above (the
// first of the scene in linear light, with its threshold, bloom and luminance cap); the post-processing pass then sums
// the levels the environment weighs and blends them with its blend mode (drivers/gles3/shaders/effects/post.glsl,
// FELLOW_GLOW). Needs float colour targets (EXT_color_buffer_float on OpenGL ES); not with multiview.
class FellowGlow {
public:
	struct Params {
		float strength = 1.0f;
		float bloom = 0.0f;
		float hdr_threshold = 1.0f;
		float hdr_scale = 2.0f;
		float luminance_cap = 12.0f;
		float luminance_multiplier = 1.0f;
		int levels = 0; // the levels to make (the highest weighed + 1)
	};

private:
	FellowGlowShaderGLES3 shader;
	RID shader_version;
	GLuint texture = 0; // the levels, as the mip levels of one texture
	GLuint temp = 0; // the horizontal passes' results, likewise
	LocalVector<GLuint> fbos; // per level: the level's, the temporary's
	Size2i size; // level 0's
	int level_count = 0;
	GLuint screen_triangle = 0;
	GLuint screen_triangle_array = 0;
	bool failed = false;

	void _free_textures();

public:
	// Makes the levels from p_scene (the internal colour buffer, p_scene_size pixels); the texture holding them (its
	// level i at level 0's size >> i), 0 where they cannot be made. Binds its framebuffers and changes the viewport, the
	// program, the vertex array, the blending and texture unit 0: the caller restores them.
	GLuint process(GLuint p_scene, const Size2i &p_scene_size, const Params &p_params);
	Size2i get_size() const { return size; }
	int get_level_count() const { return level_count; }

	~FellowGlow();
};

} // namespace GLES3

#endif // GLES3_ENABLED

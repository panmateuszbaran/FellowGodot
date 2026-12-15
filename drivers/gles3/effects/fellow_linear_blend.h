/**************************************************************************/
/*  fellow_linear_blend.h                                                 */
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
#include "drivers/gles3/shaders/effects/fellow_linear_blend.glsl.gen.h"

namespace GLES3 {

// FellowEngine (milestone 430, decision 0588): the Compatibility renderer's transparent pass blended in linear light, as
// the other renderers blend it. Stock draws the transparent pass into the picture as shown: each draw's light tone
// mapped and encoded to sRGB, then blended with the encoded picture, so a dark draw over a light background darkens it
// more than in light (about 2.2 times as much, for a thin one) and a light one brightens it less. With
// rendering/fellow/shading/compatibility_linear_blending the picture before the pass is decoded and its tone mapping
// undone into a half-float target (and a copy of it), the pass draws into the target in linear light, and a full-screen
// pass tone maps and encodes the target into the picture where the pass changed it. Needs float colour targets
// (EXT_color_buffer_float on OpenGL ES); not with MSAA or multiview.
class FellowLinearBlend {
	FellowLinearBlendShaderGLES3 shader;
	RID shader_version;
	GLuint textures[2] = { 0, 0 }; // the pass's target; the target as it was before the pass
	GLuint fbo = 0; // both, for the conversion
	GLuint screen_triangle = 0;
	GLuint screen_triangle_array = 0;
	Size2i size;
	bool failed = false;

public:
	// The picture in p_color (p_size pixels; tone mapped by the scene shader if p_tonemapped) converted into the target.
	// Leaves its own framebuffer bound; false: not here.
	bool begin(GLuint p_color, const Size2i &p_size, bool p_tonemapped, float p_luminance_multiplier);
	GLuint get_target() const { return textures[0]; }
	// The target tone mapped and encoded into the bound framebuffer's first attachment where the pass changed it. Leaves
	// the GL state the scene renderer resets.
	void resolve(bool p_tonemapped, float p_luminance_multiplier);

	~FellowLinearBlend();
};

} // namespace GLES3

#endif // GLES3_ENABLED

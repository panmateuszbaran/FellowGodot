/**************************************************************************/
/*  fellow_light_accum.h                                                  */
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

#include "core/math/rect2i.h"
#include "drivers/gles3/shaders/effects/fellow_light_resolve.glsl.gen.h"

namespace GLES3 {

// FellowEngine (milestone 402, decision 0559): every light of the Compatibility renderer's opaque pass summed in linear
// light. Stock draws a draw's lights after its first in passes of their own, each tone mapped, encoded to sRGB and added
// to the picture by the blending (decision 0552 summed the first with the base pass in linear light). With
// rendering/fellow/lights/compatibility_linear_sum_all, a frame whose opaque draws have such passes renders its opaque
// pass into a second, half-float colour attachment too: each draw's base pass writes its light there before tone mapping
// (alpha 0), each further pass adds its own (alpha 1). Where they did, a full-screen pass tone maps and encodes the sum
// once into the picture. Needs float colour targets (EXT_color_buffer_float on OpenGL ES); not with MSAA or multiview.
class FellowLightAccum {
	FellowLightResolveShaderGLES3 shader;
	RID shader_version;
	GLuint texture = 0;
	GLuint screen_triangle = 0;
	GLuint screen_triangle_array = 0;
	Size2i size;
	bool failed = false;

public:
	// The attachment for an opaque pass of p_size pixels (grown to the largest asked for); false: not here.
	bool prepare(const Size2i &p_size);
	GLuint get_texture() const { return texture; }
	// The sum tone mapped and encoded into the bound framebuffer's first attachment where further lights added theirs
	// (the accumulation detached first). Leaves the GL state the scene renderer resets.
	void resolve(bool p_tonemap, float p_luminance_multiplier);

	~FellowLightAccum();
};

} // namespace GLES3

#endif // GLES3_ENABLED

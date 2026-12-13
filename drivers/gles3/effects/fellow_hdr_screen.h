/**************************************************************************/
/*  fellow_hdr_screen.h                                                   */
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
#include "drivers/gles3/shaders/effects/fellow_hdr_screen.glsl.gen.h"

namespace GLES3 {

// FellowEngine (milestone 420, decision 0578): the Compatibility renderer's screen texture with the scene's light before
// tone mapping, as the other renderers' holds it. Stock copies the picture as shown (tone mapped and encoded to sRGB in
// the draws, or encoded only when the environment's effects are applied after them) for the materials that read
// SCREEN_TEXTURE: a refraction or a reflection taken from it is tone mapped a second time when the material's own light
// is. With rendering/fellow/shading/compatibility_hdr_screen, a full-screen pass turns that copy into the light before
// tone mapping, encoded to sRGB again (as this renderer takes a material's colours), in a half-float texture.
// Needs float colour targets (EXT_color_buffer_float on OpenGL ES); not with multiview.
class FellowHDRScreen {
	FellowHdrScreenShaderGLES3 shader;
	RID shader_version;
	GLuint texture = 0;
	GLuint fbo = 0;
	GLuint screen_triangle = 0;
	GLuint screen_triangle_array = 0;
	Size2i size;
	bool failed = false;

public:
	// p_source (the copy of the picture, p_size pixels) as the light before tone mapping, the tone mapping undone if
	// p_tonemapped; the texture written, 0 where it cannot be made. Binds its framebuffer and changes the viewport, the
	// program, the vertex array and texture unit 0: the caller restores them.
	GLuint convert(GLuint p_source, const Size2i &p_size, bool p_tonemapped, float p_luminance_multiplier);

	~FellowHDRScreen();
};

} // namespace GLES3

#endif // GLES3_ENABLED

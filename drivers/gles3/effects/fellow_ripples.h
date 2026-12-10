/**************************************************************************/
/*  fellow_ripples.h                                                      */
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

#include "drivers/gles3/shaders/effects/fellow_ripples.glsl.gen.h"

namespace GLES3 {

// FellowEngine (milestone 393, decision 0550): FellowRain3D's ripples on the Compatibility renderer — the RenderingDevice
// renderers' compute kernel (modules/fellow_fluid/fellow_rain.glsl) as a full-screen pass into a 256 x 256 half-float
// texture that tiles (rg: the water's slopes, b: its height, a: the puddles' noise), its mip levels by glGenerateMipmap
// (2 x 2 means, as the kernel's). The drops of the frame's 3 x 5 x 5 cells are worked out here, on the CPU, by the
// kernel's expressions, and handed to the pass. Made when the first rain falls on the Compatibility renderer.
class FellowRipples {
	FellowRipplesShaderGLES3 shader;
	RID shader_version;
	GLuint texture = 0;
	GLuint framebuffer = 0;
	GLuint screen_triangle = 0;
	GLuint screen_triangle_array = 0;
	bool ready = false;
	bool failed = false;

public:
	static constexpr int SIZE = 256;
	static constexpr int CELLS = 5;

	// The texture, its framebuffer and the shader (false: not here — no float colour targets).
	bool prepare();
	bool is_ready() const { return ready; }
	// The ripples at p_time (s) with drops falling at p_rain (0..1) on a tile of p_tile metres. Leaves the GL state the
	// scene renderer resets.
	void update(float p_time, float p_rain, float p_tile);
	GLuint get_texture() const { return ready ? texture : 0; }

	~FellowRipples();
};

} // namespace GLES3

#endif // GLES3_ENABLED

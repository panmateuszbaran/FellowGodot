/**************************************************************************/
/*  fellow_trample.h                                                      */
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

#include "drivers/gles3/shaders/effects/fellow_trample.glsl.gen.h"

namespace GLES3 {

// FellowEngine (milestone 368, decision 0525): FellowFoliagePusher3D's trampled plants on the Compatibility renderer —
// the RenderingDevice renderers' compute kernel as a full-screen pass, the texture ping-ponged between two. Made when a
// pusher that tramples enters the tree (its shader compiled then), not at the first footprint.
class FellowTrample {
	FellowTrampleShaderGLES3 shader;
	RID shader_version;
	GLuint textures[2] = { 0, 0 };
	GLuint framebuffers[2] = { 0, 0 };
	int current = 0;
	GLuint screen_triangle = 0;
	GLuint screen_triangle_array = 0;
	bool ready = false;
	bool failed = false;

public:
	static constexpr int SIZE = 256;
	static constexpr int MAX_STAMPS = 64; // a pass's

	// The textures, their framebuffers and the shader (false: not here — no float colour targets).
	bool prepare();
	bool is_ready() const { return ready; }
	// Stamps of 8 floats each (segment x0, z0, x1, z1; radius, strength, -, -) pressed in, `p_now` the renderer's clock
	// (s, modulo 4096). Leaves the GL state the scene renderer resets.
	void stamp(const float *p_stamps, int p_count, float p_cell, float p_now, float p_recovery);
	GLuint get_texture() const { return ready ? textures[current] : 0; }

	~FellowTrample();
};

} // namespace GLES3

#endif // GLES3_ENABLED

/**************************************************************************/
/*  fellow_snow_tracks.h                                                  */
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

#include "drivers/gles3/shaders/effects/fellow_snow_tracks.glsl.gen.h"

namespace GLES3 {

// FellowEngine (milestone 394, decision 0551): the snow's tracks on the Compatibility renderer — FellowRain3D's compute
// kernel (modules/fellow_fluid/fellow_snow_tracks.glsl) as a full-screen pass over its world-anchored, wrapping texture
// (r: how deep the snow is pressed, m), ping-ponged between two half-float textures. Each frame with work (stamps, the
// window moved, falling snow filling the tracks back) one pass a batch of stamps. Made when the first tracks are wanted.
class FellowSnowTracks {
	FellowSnowTracksShaderGLES3 shader;
	RID shader_version;
	GLuint textures[2] = { 0, 0 };
	GLuint framebuffers[2] = { 0, 0 };
	GLuint occlusion_sampler = 0;
	int current = 0;
	int size = 0;
	float cell = 0.0f;
	int32_t prev_origin[2] = { 0, 0 };
	GLuint screen_triangle = 0;
	GLuint screen_triangle_array = 0;
	bool shader_ready = false;
	bool failed = false;

	void _free_textures();

public:
	static constexpr int MAX_STAMPS = 64; // a pass's

	struct Frame {
		int32_t origin[2] = { 0, 0 }; // the window's centre (cells)
		int size = 0; // texels a side (a power of two)
		float cell = 0.0f; // m
		float refill = 0.0f; // m the falling snow fills back this frame
		// The shelter heightfield (the trackers' contact test): its centre x, z, 1 / its side x, z, its centre's height,
		// half its height (all zero: none).
		float occlusion[6] = {};
	};

	// The textures at p_size and the shader (false: not here — no float colour targets).
	bool prepare(int p_size);
	// This frame's work: the window at p_frame.origin, the stamps (8 floats each: x0, z0, x1, z1; radius, depth, the
	// presser's height, its contact height, < 0: always) pressed in. p_occlusion: the heightfield's texture (0: none).
	// Leaves the GL state the scene renderer resets.
	void update(const Frame &p_frame, const float *p_stamps, int p_count, GLuint p_occlusion);
	GLuint get_texture() const { return size > 0 ? textures[current] : 0; }

	~FellowSnowTracks();
};

} // namespace GLES3

#endif // GLES3_ENABLED

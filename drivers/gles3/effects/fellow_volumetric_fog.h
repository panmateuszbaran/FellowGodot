/**************************************************************************/
/*  fellow_volumetric_fog.h                                               */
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

#include "core/templates/local_vector.h"
#include "drivers/gles3/shaders/effects/fellow_volumetric_fog.glsl.gen.h"

namespace GLES3 {

// FellowEngine (milestone 411, decision 0568): the environment's volumetric fog on the Compatibility renderer, which stock
// draws on Forward+ only. The RenderingDevice renderers' froxel volume (renderer_rd/environment/fog.cpp) made with
// fragment passes: its slices side by side in an RGBA16F atlas (columns of slices, rows of them), lit by a density pass
// (the environment's density, scattering and emission, the directional lights with their shadows and the sun's light
// function, the ambient light and the sky's), blurred by their Gaussian along x and y, then integrated along depth by an
// inclusive scan (log2 of the slice count passes, each composing a slice with the one a step nearer). The scene shader
// and the sky read the result as theirs read the volume. One draw a pass: 3 + log2(depth) draws a frame. Needs float
// colour targets (EXT_color_buffer_float on OpenGL ES); without them there is no fog, as stock.
class FellowVolumetricFog {
public:
	static constexpr int MAX_LIGHTS = 4;

	struct Params {
		int width = 0;
		int height = 0;
		int depth = 0;
		float near_size[2] = {};
		float far_size[2] = {};
		float length = 64.0f;
		float spread = 2.0f;
		float density = 0.0f;
		float anisotropy = 0.0f;
		float scattering[3] = {}; // (times the density)
		float ambient_inject = 0.0f;
		float emission[3] = {}; // (times the density)
		float sky_contribution = 0.0f;
		float ambient[3] = {};
		float sky_lod = 5.0f;
		int light_count = 0;
		int light_function_light = -1;
		int samples = 1;
		bool filter = true;
		float light_color[MAX_LIGHTS][4] = {}; // (rgb, the shadow's slot or -1)
		float light_direction[MAX_LIGHTS][4] = {}; // (xyz, the shadow's opacity)
		float light_function[3][4] = {}; // (axes and offsets, then strength and layer)
		float radiance_xform[16] = {};
		GLuint shadow_atlas = 0;
		GLuint shadow_buffer = 0;
		int shadow_buffer_binding = 0;
		GLuint light_functions = 0;
		GLuint radiance = 0;
		// Milestone 413 (decision 0570): the omni and spot lights in the scene's blocks (their fog energies in their pad),
		// those whose shadows reach the fog drawn a pass each, and the projector array.
		int omni_count = 0;
		int spot_count = 0;
		GLuint light_buffers[2] = {}; // (the omni and spot blocks)
		int light_buffer_bindings[2] = {};
		GLuint positional_shadow_buffer = 0;
		int positional_shadow_binding = 0;
		struct ShadowedLight {
			bool spot = false;
			int index = 0;
			int shadow = 0;
			GLuint texture = 0;
		};
		LocalVector<ShadowedLight> shadowed;
		GLuint projectors = 0;
		// Milestone 416 (decision 0573): the light grid (lights/compatibility_light_grid, decision 0571), its lights read
		// by the density pass at each froxel's tile and depth bin; its parameters as the scene shader's (tiles across
		// and down, a tile's words, -; 1 / the near plane, bins per doubling of the depth, bins, lights).
		GLuint grid_lights = 0;
		GLuint grid = 0;
		float grid_values[8] = {};
	};

private:
	FellowVolumetricFogShaderGLES3 shader;
	RID shader_version;
	GLuint framebuffer = 0;
	GLuint screen_triangle = 0;
	GLuint screen_triangle_array = 0;
	GLuint textures[2] = {};
	int result = 0;
	int width = 0;
	int height = 0;
	int depth = 0;
	int columns = 0;
	int atlas_width = 0;
	int atlas_height = 0;
	bool ready = false;
	bool failed = false;

	bool _prepare();
	void _allocate(int p_width, int p_height, int p_depth);
	void _free();

public:
	// Whether this renderer can draw the fog (float colour targets, the shader compiled). Made at the first call.
	bool is_supported();
	// The volume lit and integrated for this frame. Leaves the GL state the scene renderer resets.
	bool update(const Params &p_params);
	GLuint get_texture() const { return textures[result]; }
	int get_columns() const { return columns; }
	int get_atlas_width() const { return atlas_width; }
	int get_atlas_height() const { return atlas_height; }

	FellowVolumetricFog(const String &p_defines) :
			defines(p_defines) {}
	~FellowVolumetricFog();

private:
	String defines;
};

} // namespace GLES3

#endif // GLES3_ENABLED

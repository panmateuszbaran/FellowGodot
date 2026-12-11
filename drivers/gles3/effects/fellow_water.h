/**************************************************************************/
/*  fellow_water.h                                                        */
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

#include "core/object/object_id.h"
#include "core/templates/hash_map.h"
#include "drivers/gles3/shaders/effects/fellow_water.glsl.gen.h"

namespace GLES3 {

// FellowEngine (milestone 404, decision 0561): FellowWater3D's waves on the Compatibility renderer — the node's compute
// kernels (modules/fellow_fluid/fellow_water_waves.glsl) as fragment passes, into the texture arrays its material samples
// (servers/rendering/fellow_compatibility_water.h). For each node, each frame its parameters change: the spectrum evolved
// (two RGBA32F arrays at once), the inverse FFT's 2 log2(N) Stockham stages ping-ponging between two pairs of arrays, the
// displacement, slopes and foam assembled (the foam ping-ponging between two R16F arrays), the caustics from the slopes,
// and the mip levels by glGenerateMipmap (2 x 2 means, as the kernels' downsampling). A cascade's layer a pass. Needs
// float colour targets (EXT_color_buffer_float on OpenGL ES): without them the surface stays flat.
class FellowWater {
	struct Node {
		int size = 0;
		int cascades = 0;
		GLuint h0 = 0;
		GLuint spectra[4] = {}; // (two pairs: 0, 1 and 2, 3)
		GLuint foam[2] = {};
		int foam_current = 0;
		uint64_t h0_version = 0;
		uint64_t params_version = 0;
	};

	FellowWaterShaderGLES3 shader;
	RID shader_version;
	GLuint framebuffer = 0;
	GLuint screen_triangle = 0;
	GLuint screen_triangle_array = 0;
	HashMap<ObjectID, Node> nodes;
	bool ready = false;
	bool failed = false;

	bool _prepare();
	void _allocate(Node &r_node, int p_size, int p_cascades);
	void _free(Node &r_node);
	void _attach(int p_count, const GLuint *p_textures, int p_level, int p_layer);
	void _run(Node &r_node, GLuint p_displacement, GLuint p_slopes, GLuint p_caustics, const uint8_t *p_params);

public:
	// Brings every node's waves up to its latest parameters. Leaves the GL state the scene renderer resets; false when
	// nothing was drawn.
	bool update();

	~FellowWater();
};

} // namespace GLES3

#endif // GLES3_ENABLED

/**************************************************************************/
/*  fellow_compatibility_water.h                                          */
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

#include "core/object/object_id.h"
#include "core/templates/hash_map.h"
#include "core/templates/rid.h"
#include "core/templates/vector.h"

// FellowEngine (milestone 404, decision 0561): FellowWater3D's waves on the Compatibility renderer. On the
// RenderingDevice renderers the node runs its own compute kernels (modules/fellow_fluid/fellow_water_waves.glsl); the
// Compatibility renderer has no compute, so the node hands its waves here instead (on the render thread): the three
// texture arrays its material samples (made by the node: RGBA16F, mipmapped, a layer a cascade), its spectrum h0 and each
// frame's kernel parameters (FellowWater3D::PushConstant). RasterizerSceneGLES3 runs the same steps as fragment passes
// (drivers/gles3/effects/fellow_water.h) into the node's arrays.
class FellowCompatibilityWater {
public:
	static constexpr int PARAMS_SIZE = 96; // sizeof(FellowWater3D::PushConstant)

	struct Job {
		RID displacement; // xyz: the displacement, w: the foam
		RID slopes; // sx, sz, sx^2, sz^2
		RID caustics; // two depths' light
		int size = 0; // N
		int cascades = 0;
		Vector<uint8_t> h0; // RGBA32F, N x N a cascade
		uint64_t h0_version = 0;
		Vector<uint8_t> params; // the kernels' push constant
		uint64_t params_version = 0;
	};

private:
	static HashMap<ObjectID, Job> jobs;

public:
	// The node's (render thread).
	static void set_textures(ObjectID p_node, RID p_displacement, RID p_slopes, RID p_caustics, int p_size, int p_cascades);
	static void set_spectrum(ObjectID p_node, const Vector<uint8_t> &p_h0);
	static void set_params(ObjectID p_node, const Vector<uint8_t> &p_params);
	static void remove(ObjectID p_node);
	// The renderer's.
	static HashMap<ObjectID, Job> &get_jobs() { return jobs; }
};

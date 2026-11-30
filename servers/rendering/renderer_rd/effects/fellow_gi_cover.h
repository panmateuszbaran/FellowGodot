/**************************************************************************/
/*  fellow_gi_cover.h                                                     */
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

#include "core/math/transform_3d.h"
#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"
#include "servers/rendering/rendering_device.h"

namespace RendererRD {

// FellowEngine: thin covers in SDFGI (docs/decisions/0437-gi-thin-covers.md). SDFGI's cells are 0.2 m and more: thin
// cloth (curtains, awnings, banners) is voxelized as solid blocks that close the gaps between its folds and around its
// gathered hems, and a gallery behind a curtained colonnade sees a wall where the light comes through a good part of it
// (decision 0434). A FellowGICover3D is a box around the cloth whose mid-plane carries a coverage mask (the share of each
// texel the cloth covers, seen along the box's thin axis). The cloth stays in SDFGI's cells; the rays of SDFGI's probes,
// of its cells' direct light and of the screen gather that end on a cell of it inside a cover's box take its light for
// the covered share where they cross the plane and go on past it for the rest (fellow_gi_cover_inc.glsl). The scene side
// hands each cover over on the render thread; the passes bind the covers' uniform buffer and their masks (a texture
// array), which always exist (no cover: the count is 0, and every pass is as before).
class FellowGICover {
public:
	static constexpr int MAX_COVERS = 64;
	static constexpr int MASK_SIZE = 64;

private:
	static FellowGICover *singleton;

	struct Cover {
		Transform3D xform; // the box's centre and axes (global); its z is the thin axis
		Vector3 size; // m, along the box's axes
		float strength = 1.0f; // the mask's coverage times this
		Vector<uint8_t> mask; // MASK_SIZE x MASK_SIZE, row 0 at the box's -y side, texel 0 at its -x side
		int layer = -1;
		bool mask_dirty = true;
	};

	HashMap<uint32_t, Cover> covers;
	LocalVector<int> free_layers;
	RID ubo;
	RID masks;
	bool ubo_dirty = true;

	FellowGICover();
	void _create();

public:
	static FellowGICover *get_singleton();
	static void finalize();
	~FellowGICover();

	// The render thread.
	void set_cover(uint32_t p_id, const Transform3D &p_xform, const Vector3 &p_size, float p_strength, const Vector<uint8_t> &p_mask);
	void free_cover(uint32_t p_id);
	// The covers' uniform buffer and masks, made on first use and brought up to date (before a pass records that reads
	// them).
	RID get_ubo();
	RID get_masks();
	uint32_t get_count() const { return covers.size(); }
};

} // namespace RendererRD

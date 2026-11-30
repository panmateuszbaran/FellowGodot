/**************************************************************************/
/*  fellow_gi_cover_3d.h                                                  */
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

#include "core/templates/local_vector.h"
#include "scene/3d/node_3d.h"

// FellowEngine (milestone 294, decision 0437): thin cloth — curtains, awnings, banners — as SDFGI sees it. SDFGI's cells
// are 0.2 m and more: folded cloth is voxelized as solid blocks that close the gaps between its folds and around its
// gathered hems, and what lies behind it sees a wall where the light comes through a good part of it. A FellowGICover3D
// is a box of `size` (its z the thin axis) around the cloth whose mid-plane carries the share of each of its 64 x 64
// texels the cloth covers, seen along z (`mask_from_meshes`: from its MeshInstance3D descendants' triangles; off: all of
// it). The cloth stays in SDFGI's cells, its light theirs; a ray of SDFGI's probes, of its cells' direct light or of the
// screen gather that ends on a cell of it inside the box takes the cloth's light for the share the mask covers where it
// crosses the plane (times `strength`) and goes on past the cloth for the rest. Forward+ only; up to 64 covers.
class FellowGICover3D : public Node3D {
	GDCLASS(FellowGICover3D, Node3D);

public:
	static constexpr int MASK_SIZE = 64;

private:
	Vector3 size = Vector3(2.0f, 3.0f, 0.3f);
	float strength = 1.0f;
	bool mask_from_meshes = true;

	uint32_t cover_id = 0;
	static uint32_t next_cover_id;
	bool registered = false;
	bool update_queued = false;
	int mesh_count = 0;
	float coverage = 0.0f;
	Vector<uint8_t> mask;

	void _queue_update();
	void _update();
	void _build_mask();
	void _push();
	void _release();

	static void _rt_set(uint32_t p_id, const Transform3D &p_xform, const Vector3 &p_size, float p_strength, const Vector<uint8_t> &p_mask);
	static void _rt_free(uint32_t p_id);

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_size(const Vector3 &p_size);
	Vector3 get_size() const { return size; }
	void set_strength(float p_strength);
	float get_strength() const { return strength; }
	void set_mask_from_meshes(bool p_enable);
	bool is_mask_from_meshes() const { return mask_from_meshes; }

	// The mask's mean (0..1): how much of the box's face the cloth covers.
	float get_coverage() const { return coverage; }
	// The mask again from the meshes now (after what it holds has changed).
	void rebuild();

	PackedStringArray get_configuration_warnings() const override;

	FellowGICover3D();
	~FellowGICover3D();
};

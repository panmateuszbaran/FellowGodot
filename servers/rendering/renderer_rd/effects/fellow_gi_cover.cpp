/**************************************************************************/
/*  fellow_gi_cover.cpp                                                   */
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

#include "fellow_gi_cover.h"

namespace RendererRD {

// The covers' uniform buffer (std140): uvec4 count, then per cover the three rows of the affine map from world space to
// its unit box (x, y the mask's axes, z the thin one; the box [-0.5, 0.5]^3) and its parameters (x the strength, y the
// mask's layer) — fellow_gi_cover_inc.glsl.
struct FellowGICoverUBO {
	uint32_t count[4];
	float data[FellowGICover::MAX_COVERS][16];
};

FellowGICover *FellowGICover::singleton = nullptr;

FellowGICover::FellowGICover() {
	for (int i = MAX_COVERS - 1; i >= 0; i--) {
		free_layers.push_back(i);
	}
}

FellowGICover::~FellowGICover() {
	RD *rd = RD::get_singleton();
	if (rd) {
		if (ubo.is_valid()) {
			rd->free_rid(ubo);
		}
		if (masks.is_valid()) {
			rd->free_rid(masks);
		}
	}
}

FellowGICover *FellowGICover::get_singleton() {
	if (!singleton && RD::get_singleton()) {
		singleton = memnew(FellowGICover);
	}
	return singleton;
}

void FellowGICover::finalize() {
	if (singleton) {
		memdelete(singleton);
		singleton = nullptr;
	}
}

void FellowGICover::_create() {
	RD *rd = RD::get_singleton();
	FellowGICoverUBO zero = {};
	Vector<uint8_t> ubo_data;
	ubo_data.resize(sizeof(FellowGICoverUBO));
	memcpy(ubo_data.ptrw(), &zero, sizeof(FellowGICoverUBO));
	ubo = rd->uniform_buffer_create(sizeof(FellowGICoverUBO), ubo_data);
	rd->set_resource_name(ubo, "FellowEngine GI covers");

	RD::TextureFormat tf;
	tf.format = RD::DATA_FORMAT_R8_UNORM;
	tf.texture_type = RD::TEXTURE_TYPE_2D_ARRAY;
	tf.width = MASK_SIZE;
	tf.height = MASK_SIZE;
	tf.array_layers = MAX_COVERS;
	tf.usage_bits = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_CAN_UPDATE_BIT;
	Vector<uint8_t> layer;
	layer.resize(MASK_SIZE * MASK_SIZE);
	memset(layer.ptrw(), 0, layer.size());
	Vector<Vector<uint8_t>> layers;
	for (int i = 0; i < MAX_COVERS; i++) {
		layers.push_back(layer);
	}
	masks = rd->texture_create(tf, RD::TextureView(), layers);
	rd->set_resource_name(masks, "FellowEngine GI cover masks");
	ubo_dirty = true;
}

void FellowGICover::set_cover(uint32_t p_id, const Transform3D &p_xform, const Vector3 &p_size, float p_strength, const Vector<uint8_t> &p_mask) {
	Cover *c = covers.getptr(p_id);
	if (!c) {
		if (free_layers.is_empty()) {
			ERR_PRINT_ONCE("FellowGICover3D: more than 64 covers; the rest are left out.");
			return;
		}
		c = &covers.insert(p_id, Cover())->value;
		c->layer = free_layers[free_layers.size() - 1];
		free_layers.resize(free_layers.size() - 1);
	}
	c->xform = p_xform;
	c->size = Vector3(MAX(p_size.x, 0.001f), MAX(p_size.y, 0.001f), MAX(p_size.z, 0.001f));
	c->strength = p_strength;
	if (p_mask.size() == MASK_SIZE * MASK_SIZE && p_mask != c->mask) {
		c->mask = p_mask;
		c->mask_dirty = true;
	}
	ubo_dirty = true;
}

void FellowGICover::free_cover(uint32_t p_id) {
	Cover *c = covers.getptr(p_id);
	if (!c) {
		return;
	}
	free_layers.push_back(c->layer);
	covers.erase(p_id);
	ubo_dirty = true;
}

RID FellowGICover::get_ubo() {
	RD *rd = RD::get_singleton();
	if (ubo.is_null()) {
		_create();
	}
	for (KeyValue<uint32_t, Cover> &kv : covers) {
		Cover &c = kv.value;
		if (c.mask_dirty && c.mask.size() == MASK_SIZE * MASK_SIZE) {
			rd->texture_update(masks, c.layer, c.mask);
			c.mask_dirty = false;
		}
	}
	if (ubo_dirty) {
		FellowGICoverUBO u = {};
		uint32_t n = 0;
		for (const KeyValue<uint32_t, Cover> &kv : covers) {
			const Cover &c = kv.value;
			const Transform3D inv = c.xform.affine_inverse();
			for (int r = 0; r < 3; r++) {
				const float s = 1.0f / c.size[r];
				u.data[n][r * 4 + 0] = inv.basis.rows[r].x * s;
				u.data[n][r * 4 + 1] = inv.basis.rows[r].y * s;
				u.data[n][r * 4 + 2] = inv.basis.rows[r].z * s;
				u.data[n][r * 4 + 3] = inv.origin[r] * s;
			}
			u.data[n][12] = c.strength;
			u.data[n][13] = float(c.layer);
			n++;
		}
		u.count[0] = n;
		rd->buffer_update(ubo, 0, sizeof(FellowGICoverUBO), &u);
		ubo_dirty = false;
	}
	return ubo;
}

RID FellowGICover::get_masks() {
	get_ubo();
	return masks;
}

} // namespace RendererRD

/**************************************************************************/
/*  fellow_gi_cover_3d.cpp                                                */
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

#include "fellow_gi_cover_3d.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "scene/3d/mesh_instance_3d.h"
#include "servers/rendering/renderer_rd/effects/fellow_gi_cover.h"
#include "servers/rendering/rendering_server.h"

#include "modules/fellow_fluid/fellow_node_warnings.h"

uint32_t FellowGICover3D::next_cover_id = 1;

FellowGICover3D::FellowGICover3D() {
	cover_id = next_cover_id++;
	set_notify_transform(true);
}

FellowGICover3D::~FellowGICover3D() {
}

void FellowGICover3D::_rt_set(uint32_t p_id, const Transform3D &p_xform, const Vector3 &p_size, float p_strength, const Vector<uint8_t> &p_mask) {
	RendererRD::FellowGICover *covers = RendererRD::FellowGICover::get_singleton();
	if (covers) {
		covers->set_cover(p_id, p_xform, p_size, p_strength, p_mask);
	}
}

void FellowGICover3D::_rt_free(uint32_t p_id) {
	RendererRD::FellowGICover *covers = RendererRD::FellowGICover::get_singleton();
	if (covers) {
		covers->free_cover(p_id);
	}
}

void FellowGICover3D::set_size(const Vector3 &p_size) {
	size = Vector3(MAX(p_size.x, 0.01f), MAX(p_size.y, 0.01f), MAX(p_size.z, 0.01f));
	update_gizmos();
	_queue_update();
}

void FellowGICover3D::set_strength(float p_strength) {
	strength = CLAMP(p_strength, 0.0f, 1.0f);
	if (registered) {
		_push();
	}
}

void FellowGICover3D::set_mask_from_meshes(bool p_enable) {
	mask_from_meshes = p_enable;
	_queue_update();
	update_configuration_warnings();
}

void FellowGICover3D::rebuild() {
	_queue_update();
}

void FellowGICover3D::_queue_update() {
	if (!is_inside_tree() || update_queued) {
		return;
	}
	update_queued = true;
	callable_mp(this, &FellowGICover3D::_update).call_deferred();
}

void FellowGICover3D::_update() {
	update_queued = false;
	if (!is_inside_tree() || !is_visible_in_tree()) {
		_release();
		return;
	}
	_build_mask();
	_push();
	update_configuration_warnings();
}

// The share of each texel of the box's mid-plane the meshes it holds cover, seen along its z: their triangles (those
// that reach into the box's slab) rasterized at four times the mask's resolution, every sample inside one counted.
void FellowGICover3D::_build_mask() {
	const int ss = 4;
	const int n = MASK_SIZE * ss;
	mask.resize(MASK_SIZE * MASK_SIZE);
	mesh_count = 0;
	if (!mask_from_meshes) {
		memset(mask.ptrw(), 255, mask.size());
		coverage = 1.0f;
		return;
	}
	Vector<uint8_t> hits;
	hits.resize(n * n);
	memset(hits.ptrw(), 0, hits.size());
	uint8_t *h = hits.ptrw();
	const Transform3D to_local = get_global_transform().affine_inverse();
	const Vector3 half = size * 0.5f;
	TypedArray<Node> meshes = find_children("*", "MeshInstance3D", true, false);
	for (int m = 0; m < meshes.size(); m++) {
		const MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(meshes[m]);
		if (!mi || mi->get_mesh().is_null()) {
			continue;
		}
		mesh_count++;
		const Ref<Mesh> mesh = mi->get_mesh();
		const Transform3D xf = to_local * mi->get_global_transform();
		for (int s = 0; s < mesh->get_surface_count(); s++) {
			if (mesh->surface_get_primitive_type(s) != Mesh::PRIMITIVE_TRIANGLES) {
				continue;
			}
			const Array arrays = mesh->surface_get_arrays(s);
			const PackedVector3Array verts = arrays[Mesh::ARRAY_VERTEX];
			const PackedInt32Array index = arrays[Mesh::ARRAY_INDEX];
			const int tris = index.is_empty() ? verts.size() / 3 : index.size() / 3;
			for (int t = 0; t < tris; t++) {
				Vector3 p[3];
				for (int k = 0; k < 3; k++) {
					p[k] = xf.xform(verts[index.is_empty() ? t * 3 + k : index[t * 3 + k]]);
				}
				if ((p[0].z > half.z && p[1].z > half.z && p[2].z > half.z) || (p[0].z < -half.z && p[1].z < -half.z && p[2].z < -half.z)) {
					continue; // outside the slab
				}
				// To samples: x, y in [0, n).
				Vector2 q[3];
				for (int k = 0; k < 3; k++) {
					q[k] = Vector2((p[k].x / size.x + 0.5f) * n, (p[k].y / size.y + 0.5f) * n);
				}
				const real_t area = (q[1] - q[0]).cross(q[2] - q[0]);
				if (Math::abs(area) < 1e-9) {
					continue; // edge-on
				}
				const int x0 = MAX(0, int(Math::floor(MIN(q[0].x, MIN(q[1].x, q[2].x)))));
				const int x1 = MIN(n - 1, int(Math::ceil(MAX(q[0].x, MAX(q[1].x, q[2].x)))));
				const int y0 = MAX(0, int(Math::floor(MIN(q[0].y, MIN(q[1].y, q[2].y)))));
				const int y1 = MIN(n - 1, int(Math::ceil(MAX(q[0].y, MAX(q[1].y, q[2].y)))));
				const real_t sign = area > 0 ? 1.0 : -1.0;
				for (int y = y0; y <= y1; y++) {
					for (int x = x0; x <= x1; x++) {
						const Vector2 c(x + 0.5f, y + 0.5f);
						const real_t e0 = (q[1] - q[0]).cross(c - q[0]) * sign;
						const real_t e1 = (q[2] - q[1]).cross(c - q[1]) * sign;
						const real_t e2 = (q[0] - q[2]).cross(c - q[2]) * sign;
						if (e0 >= 0 && e1 >= 0 && e2 >= 0) {
							h[y * n + x] = 1;
						}
					}
				}
			}
		}
	}
	uint8_t *w = mask.ptrw();
	uint64_t total = 0;
	for (int y = 0; y < MASK_SIZE; y++) {
		for (int x = 0; x < MASK_SIZE; x++) {
			int count = 0;
			for (int j = 0; j < ss; j++) {
				for (int i = 0; i < ss; i++) {
					count += h[(y * ss + j) * n + x * ss + i];
				}
			}
			w[y * MASK_SIZE + x] = uint8_t((count * 255 + ss * ss / 2) / (ss * ss));
			total += w[y * MASK_SIZE + x];
		}
	}
	coverage = float(total) / (255.0f * MASK_SIZE * MASK_SIZE);
}

void FellowGICover3D::_push() {
	if (!is_inside_tree() || mask.size() != MASK_SIZE * MASK_SIZE) {
		return;
	}
	RS::get_singleton()->call_on_render_thread(callable_mp_static(&FellowGICover3D::_rt_set).bind(cover_id, get_global_transform(), size, strength, mask));
	registered = true;
}

void FellowGICover3D::_release() {
	if (registered) {
		RS::get_singleton()->call_on_render_thread(callable_mp_static(&FellowGICover3D::_rt_free).bind(cover_id));
		registered = false;
	}
}

void FellowGICover3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			_queue_update();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			_release();
		} break;
		case NOTIFICATION_TRANSFORM_CHANGED: {
			if (registered) {
				_push();
			}
		} break;
		case NOTIFICATION_VISIBILITY_CHANGED: {
			if (is_visible_in_tree()) {
				_queue_update();
			} else {
				_release();
			}
		} break;
	}
}

PackedStringArray FellowGICover3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	if (FellowWarnings::compatibility() || FellowWarnings::mobile()) {
		warnings.push_back(RTR("SDFGI is the Forward+ renderer's only: this node does nothing with this one."));
	}
	if (mask_from_meshes && is_inside_tree() && find_children("*", "MeshInstance3D", true, false).is_empty()) {
		warnings.push_back(RTR("It holds no MeshInstance3D: its mask is empty and it covers nothing. Put the cloth under it, or turn Mask From Meshes off for a cover all over."));
	} else if (mask_from_meshes && mesh_count > 0 && coverage <= 0.0f) {
		warnings.push_back(RTR("None of the meshes it holds reaches into its box (its z is the thin axis): it covers nothing."));
	}
	return warnings;
}

void FellowGICover3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_size", "size"), &FellowGICover3D::set_size);
	ClassDB::bind_method(D_METHOD("get_size"), &FellowGICover3D::get_size);
	ClassDB::bind_method(D_METHOD("set_strength", "strength"), &FellowGICover3D::set_strength);
	ClassDB::bind_method(D_METHOD("get_strength"), &FellowGICover3D::get_strength);
	ClassDB::bind_method(D_METHOD("set_mask_from_meshes", "enable"), &FellowGICover3D::set_mask_from_meshes);
	ClassDB::bind_method(D_METHOD("is_mask_from_meshes"), &FellowGICover3D::is_mask_from_meshes);
	ClassDB::bind_method(D_METHOD("get_coverage"), &FellowGICover3D::get_coverage);
	ClassDB::bind_method(D_METHOD("rebuild"), &FellowGICover3D::rebuild);

	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "size", PROPERTY_HINT_NONE, "suffix:m"), "set_size", "get_size");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "strength", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_strength", "get_strength");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "mask_from_meshes"), "set_mask_from_meshes", "is_mask_from_meshes");
}

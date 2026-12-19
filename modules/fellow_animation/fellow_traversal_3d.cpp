/**************************************************************************/
/*  fellow_traversal_3d.cpp                                               */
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

#include "fellow_traversal_3d.h"

#include "fellow_ladder_3d.h"
#include "fellow_traversal_pose_3d.h"

#include "core/config/engine.h"
#include "core/object/class_db.h"
#include "core/os/os.h"
#include "scene/3d/mesh_instance_3d.h"
#include "scene/3d/physics/character_body_3d.h"
#include "scene/3d/physics/collision_shape_3d.h"
#include "scene/3d/physics/rigid_body_3d.h"
#include "scene/resources/3d/box_shape_3d.h"
#include "scene/resources/3d/capsule_shape_3d.h"
#include "scene/resources/3d/cylinder_shape_3d.h"
#include "scene/resources/3d/sphere_shape_3d.h"
#include "scene/resources/3d/world_3d.h"
#include "scene/resources/immediate_mesh.h"
#include "scene/resources/material.h"
#include "servers/physics_3d/physics_server_3d.h"

namespace {

const Vector3 UP(0, 1, 0);
// Milestone 148 (decision 0276): climbing a wall's face.
const float CLIMB_CHEST = 1.2f; // m over the feet: the point on the face the body climbs by
const float CLIMB_GAP = 0.08f; // m between the capsule and the face
const float CLIMB_HANDS = 1.6f; // m over the feet, the lower hand
const float CLIMB_FEET = 0.25f; // m over the feet, the lower foot
const float CLIMB_STEP = 0.3f; // m: a hand's or foot's step
const double CLIMB_GRAB = 0.25; // s onto the face before it moves
const float CLIMB_OUT_STEP = 0.08f; // m: the steps the capsule is pushed out from the face by to fit (milestone 150)
const float CLIMB_OUT_MAX = 0.48f; // m: the most (a string course, a cornice, a plinth's top)
const float CLIMB_OUT_AHEAD = 0.3f; // m: standing out for what is this far ahead along the move
const float CLIMB_OUT_RATE = 3.0f; // m/s: out from the face (for what stands out of it)
const float CLIMB_IN_RATE = 0.8f; // m/s: back in towards it
// Milestone 151 (decision 0282): a reach up to a ledge within hang_reach_up, hand over hand (s).
const double REACH_UP_DURATION = 0.75;
// Milestone 152 (decision 0285): a reach across to a ledge to the side within hang_reach_side (s).
const double REACH_SIDE_DURATION = 0.8;
// Milestone 152 (decision 0289): over a parapet from a hang, the share of the move that is the mantle onto its top.
const float OVER_SPLIT = 0.74f;
// Milestone 153 (decision 0290): a leap's push off the wall, the share of its flight.
const float LEAP_PUSH = 0.25f;
// Milestone 156 (decision 0296): a mantle with a clip's root motion, the share of it over which the body held at the wall
// is let go towards the clip's root.
// Milestone 195 (decision 0337), in its place: the body's way along the ground through such a mantle is the clip's, held
// off the wall's face until the feet are within MANTLE_CROSS of the top (a share of the rise, at most MANTLE_CROSS_MAX),
// the hold eased in, and let go into the clip's way at no more than MANTLE_CATCH_UP faster than it.
const float MANTLE_CROSS = 0.2f;
const float MANTLE_CROSS_MAX = 0.3f; // m
const float MANTLE_EASE = 0.08f; // m: the hold eased in over about this much of the way
const float MANTLE_CATCH_UP = 2.0f; // m/s over the clip's own speed, letting go
// Milestone 458 (decision 0616): the most a clip's rise up to its hands' contact is scaled by (beyond, or where it
// barely rises, the difference is spread over the time), as FellowMotionWarp3D's max_scale.
const float CONTACT_MAX_SCALE = 4.0f;
// Milestone 459 (decision 0617): the most the window up to the hands' contact is slowed by.
const float CONTACT_MAX_STRETCH = 2.0f;
// Milestone 195 (decision 0337): a braced foot's ankle out from the stone (0.12 m had put the mannequin's ball of the
// foot, 15 cm from its ankle, 3 cm into the wall with the foot flat).
const float HANG_FOOT_OUT = 0.15f;

Vector3 flat(const Vector3 &p_v) {
	return Vector3(p_v.x, 0.0f, p_v.z);
}

float smooth(float p_x) {
	const float x = CLAMP(p_x, 0.0f, 1.0f);
	return x * x * (3.0f - 2.0f * x);
}

// 0 before p_a, up to 1 at p_b, 1 until p_c, down to 0 at p_d (smoothly).
float window(float p_t, float p_a, float p_b, float p_c, float p_d) {
	if (p_t <= p_a || p_t >= p_d) {
		return 0.0f;
	}
	if (p_t < p_b) {
		return smooth((p_t - p_a) / MAX(p_b - p_a, 1e-4f));
	}
	if (p_t <= p_c) {
		return 1.0f;
	}
	return 1.0f - smooth((p_t - p_c) / MAX(p_d - p_c, 1e-4f));
}

// Milestone 153 (decision 0290): a leap's progress at p_x (0-1 of its flight): from rest, speeding up through the push
// off the wall (the first p_push), then on at a speed that ends at p_end times the push's.
float leap_curve(float p_x, float p_push, float p_end) {
	const float x = CLAMP(p_x, 0.0f, 1.0f);
	const float peak = 1.0f / (p_push * 0.5f + (1.0f - p_push) * (1.0f + p_end) * 0.5f);
	if (x < p_push) {
		return peak * x * x / (2.0f * p_push);
	}
	const float d = x - p_push;
	return peak * p_push * 0.5f + peak * d - peak * (1.0f - p_end) * d * d / (2.0f * (1.0f - p_push));
}

int clip_slot(FellowTraversal3D::Kind p_kind) {
	return p_kind == FellowTraversal3D::KIND_LOW ? 0 : (p_kind == FellowTraversal3D::KIND_HIGH ? 1 : 2);
}

} // namespace

FellowTraversal3D::GlobalStats FellowTraversal3D::global_stats;

FellowTraversal3D::FellowTraversal3D() {
}

Dictionary FellowTraversal3D::get_global_stats() {
	Dictionary d;
	d["checks"] = int64_t(global_stats.checks.get());
	d["check_usec"] = int64_t(global_stats.check_usec.get());
	d["steps"] = int64_t(global_stats.steps.get());
	d["step_usec"] = int64_t(global_stats.step_usec.get());
	d["mantles_low"] = int64_t(global_stats.mantles[0].get());
	d["mantles_high"] = int64_t(global_stats.mantles[1].get());
	d["vaults"] = int64_t(global_stats.mantles[2].get());
	d["poses"] = int64_t(global_stats.poses.get());
	d["pose_usec"] = int64_t(global_stats.pose_usec.get());
	d["hangs"] = int64_t(global_stats.hangs.get());
	d["transfers"] = int64_t(global_stats.transfers.get());
	d["ladders"] = int64_t(global_stats.ladders.get());
	d["climbs"] = int64_t(global_stats.climbs.get());
	return d;
}

void FellowTraversal3D::reset_global_stats() {
	for (SafeNumeric<uint64_t> *v : { &global_stats.checks, &global_stats.check_usec, &global_stats.steps, &global_stats.step_usec, &global_stats.mantles[0], &global_stats.mantles[1], &global_stats.mantles[2], &global_stats.poses, &global_stats.pose_usec, &global_stats.hangs, &global_stats.transfers, &global_stats.ladders, &global_stats.climbs }) {
		v->set(0);
	}
}

FellowTraversal3D::~FellowTraversal3D() {
	PhysicsServer3D *ps = PhysicsServer3D::get_singleton();
	if (ps) {
		if (probe_shape.is_valid()) {
			ps->free_rid(probe_shape);
		}
		if (body_shape.is_valid()) {
			ps->free_rid(body_shape);
		}
	}
}

CollisionObject3D *FellowTraversal3D::_get_body() const {
	if (!body_path.is_empty()) {
		return Object::cast_to<CollisionObject3D>(get_node_or_null(body_path));
	}
	return Object::cast_to<CollisionObject3D>(get_parent());
}

void FellowTraversal3D::_read_body_shape(CollisionObject3D *p_body) {
	for (int i = 0; i < p_body->get_child_count(); i++) {
		const CollisionShape3D *cs = Object::cast_to<CollisionShape3D>(p_body->get_child(i));
		if (!cs || cs->is_disabled() || cs->get_shape().is_null()) {
			continue;
		}
		const Ref<Shape3D> s = cs->get_shape();
		if (const CapsuleShape3D *c = Object::cast_to<CapsuleShape3D>(s.ptr())) {
			radius = c->get_radius();
			height = MAX(c->get_height(), radius * 2.0f);
		} else if (const CylinderShape3D *cy = Object::cast_to<CylinderShape3D>(s.ptr())) {
			radius = cy->get_radius();
			height = cy->get_height();
		} else if (const BoxShape3D *b = Object::cast_to<BoxShape3D>(s.ptr())) {
			radius = MAX(b->get_size().x, b->get_size().z) * 0.5f;
			height = b->get_size().y;
		} else if (const SphereShape3D *sp = Object::cast_to<SphereShape3D>(s.ptr())) {
			radius = sp->get_radius();
			height = radius * 2.0f;
		} else {
			continue;
		}
		shape_center = cs->get_transform().origin;
		return;
	}
}

Vector3 FellowTraversal3D::_feet_of(const Transform3D &p_body_xf) const {
	return p_body_xf.xform(shape_center - Vector3(0.0f, height * 0.5f, 0.0f));
}

Transform3D FellowTraversal3D::_body_at(const Vector3 &p_feet, const Basis &p_basis) const {
	return Transform3D(p_basis, p_feet - p_basis.xform(shape_center - Vector3(0.0f, height * 0.5f, 0.0f)));
}

Vector3 FellowTraversal3D::_body_velocity(CollisionObject3D *p_body, double p_delta) {
	const Vector3 origin = p_body->get_global_position();
	Vector3 v;
	if (const CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(p_body)) {
		v = cb->get_velocity();
	} else if (const RigidBody3D *rb = Object::cast_to<RigidBody3D>(p_body)) {
		v = rb->get_linear_velocity();
	} else if (has_last_origin && p_delta > 0.0) {
		v = (origin - last_body_origin) / p_delta;
	}
	last_body_origin = origin;
	has_last_origin = true;
	return v;
}

bool FellowTraversal3D::_capsule_free(const Vector3 &p_feet, float p_radius, float p_height, const HashSet<RID> &p_exclude) const {
	CollisionObject3D *body = _get_body();
	PhysicsServer3D *ps = PhysicsServer3D::get_singleton();
	const float h = MAX(p_height, p_radius * 2.0f);
	if (p_radius != body_shape_radius || h != body_shape_height) {
		Dictionary shape_data;
		shape_data["radius"] = p_radius;
		shape_data["height"] = h;
		ps->shape_set_data(body_shape, shape_data);
		body_shape_radius = p_radius;
		body_shape_height = h;
	}
	PhysicsDirectSpaceState3D::ShapeParameters sp;
	sp.shape_rid = body_shape;
	sp.transform = Transform3D(Basis(), p_feet + UP * (MAX(p_height, p_radius * 2.0f) * 0.5f));
	sp.exclude = p_exclude;
	sp.collision_mask = collision_mask;
	PhysicsDirectSpaceState3D::ShapeResult r;
	return body->get_world_3d()->get_direct_space_state()->intersect_shape(sp, &r, 1) == 0;
}

// p_min_height (milestone 151): the lowest top looked for over the feet (below it nothing is seen: hanging, what the
// hands hold, not a ledge under it that stands out more); negative: min_height.
FellowTraversal3D::Ledge FellowTraversal3D::_check(const Vector3 &p_direction, bool p_in_air, float p_speed, float p_min_height) {
	const uint64_t t0 = OS::get_singleton()->get_ticks_usec();
	const Ledge l = _check_ledge(p_direction, p_in_air, p_speed, p_min_height);
	global_stats.checks.increment();
	global_stats.check_usec.add(OS::get_singleton()->get_ticks_usec() - t0);
	return l;
}

FellowTraversal3D::Ledge FellowTraversal3D::_check_ledge(const Vector3 &p_direction, bool p_in_air, float p_speed, float p_min_height) {
	Ledge l;
	CollisionObject3D *body = _get_body();
	if (!body || !body->is_inside_tree() || body->get_world_3d().is_null()) {
		l.reason = "no body";
		return l;
	}
	PhysicsServer3D *ps = PhysicsServer3D::get_singleton();
	if (probe_shape.is_null()) {
		probe_shape = ps->capsule_shape_create();
		body_shape = ps->capsule_shape_create();
	}
	_read_body_shape(body);
	PhysicsDirectSpaceState3D *space = body->get_world_3d()->get_direct_space_state();
	const Transform3D bx = body->get_global_transform();
	const Vector3 feet = _feet_of(bx);
	Vector3 d = flat(p_direction);
	if (d.length() < 1e-3f) {
		d = flat(-bx.basis.get_column(2));
	}
	if (d.length() < 1e-3f) {
		l.reason = "no direction";
		return l;
	}
	d.normalize();
	HashSet<RID> exclude;
	exclude.insert(body->get_rid());
	const float lo = p_min_height >= 0.0f ? p_min_height : min_height;
	float hi = max_height + (p_in_air ? 0.5f : 0.0f); // hanging, the feet are lower than standing
	if (p_min_height >= 0.0f) {
		hi = MAX(hi, lo + 0.5f);
	}
	// A ceiling over the body bounds the heights searched (a probe through it would find the ceiling, not a wall).
	bool ceiling = false;
	{
		PhysicsDirectSpaceState3D::RayParameters cq;
		cq.from = feet + UP * (height * 0.5f);
		cq.to = feet + UP * (hi + 0.15f);
		cq.exclude = exclude;
		cq.collision_mask = collision_mask;
		PhysicsDirectSpaceState3D::RayResult cres;
		if (space->intersect_ray(cq, cres) && cres.position.y - feet.y - 0.05f < hi + 0.1f) {
			hi = MIN(hi, cres.position.y - feet.y - 0.05f);
			ceiling = true;
		}
	}
	if (hi < lo + 0.1f) {
		l.reason = "no room above";
		return l;
	}

	// 1. A wall within reach: a capsule over the heights a ledge may have, swept forward from the body's axis.
	const float pr = radius * 0.75f;
	const float ph = MAX(hi - lo, pr * 2.0f + 0.01f);
	Dictionary shape_data;
	shape_data["radius"] = pr;
	shape_data["height"] = ph;
	ps->shape_set_data(probe_shape, shape_data);
	PhysicsDirectSpaceState3D::ShapeParameters sp;
	sp.shape_rid = probe_shape;
	sp.transform = Transform3D(Basis(), Vector3(feet.x, feet.y + (lo + hi) * 0.5f, feet.z));
	sp.motion = d * (reach_distance + reach_extra + radius - pr);
	sp.exclude = exclude;
	sp.collision_mask = collision_mask;
	real_t safe = 1.0;
	real_t unsafe = 1.0;
	if (!space->cast_motion(sp, safe, unsafe) || unsafe >= 1.0) {
		l.reason = "no wall";
		return l;
	}
	PhysicsDirectSpaceState3D::ShapeParameters rp = sp;
	rp.transform.origin += sp.motion * unsafe;
	rp.motion = Vector3();
	PhysicsDirectSpaceState3D::ShapeRestInfo ri;
	if (!space->rest_info(rp, &ri)) {
		l.reason = "no wall";
		return l;
	}
	Vector3 wn = flat(ri.normal);
	if (wn.length() < 0.6f) {
		l.reason = "no wall"; // a slope or a ceiling
		return l;
	}
	Vector3 inward = -wn.normalized();
	if (inward.dot(d) < Math::cos(Math::deg_to_rad(max_wall_angle))) {
		l.reason = "wall at an angle";
		return l;
	}

	// 2. The top: a ray down just inside the wall's face, from above the highest ledge.
	const float in = MAX(0.12f, radius * 0.4f);
	const Vector3 column = ri.point + inward * in;
	PhysicsDirectSpaceState3D::RayParameters rq;
	rq.from = Vector3(column.x, feet.y + hi + (ceiling ? 0.0f : 0.1f), column.z);
	rq.to = Vector3(column.x, feet.y + lo - 0.1f, column.z);
	rq.exclude = exclude;
	rq.collision_mask = collision_mask;
	rq.hit_from_inside = true;
	PhysicsDirectSpaceState3D::RayResult rr;
	if (!space->intersect_ray(rq, rr)) {
		l.reason = "no top"; // thinner than the column (a pole)
		return l;
	}
	if (rr.normal == Vector3() || rr.position.is_equal_approx(rq.from)) {
		l.kind = KIND_TOO_HIGH;
		l.reason = "too high";
		l.height = hi;
		return l;
	}
	const Vector3 top = rr.position;
	l.height = top.y - feet.y;
	l.top_normal = rr.normal;
	l.collider = rr.collider_id;
	if (l.height < lo) {
		l.kind = KIND_STEP;
		return l;
	}
	if (l.height > hi) {
		l.kind = KIND_TOO_HIGH;
		l.reason = "too high";
		return l;
	}
	if (rr.normal.y < Math::cos(Math::deg_to_rad(max_ledge_slope))) {
		l.kind = KIND_BLOCKED;
		l.reason = "slope";
		return l;
	}
	// The edge: the wall's face found again level with the top (a leaning wall's face moves with height).
	Vector3 face = ri.point;
	{
		PhysicsDirectSpaceState3D::RayParameters fq;
		fq.from = Vector3(feet.x, top.y - 0.06f, feet.z);
		fq.to = fq.from + inward * (radius + reach_distance + reach_extra + in + 0.3f);
		fq.exclude = exclude;
		fq.collision_mask = collision_mask;
		PhysicsDirectSpaceState3D::RayResult fr;
		if (space->intersect_ray(fq, fr) && flat(fr.normal).length() > 0.6f && -flat(fr.normal).normalized().dot(inward) > 0.7f) {
			face = fr.position;
			inward = -flat(fr.normal).normalized();
		}
	}
	const Vector3 edge(face.x, top.y, face.z);
	l.edge = edge;
	l.inward = inward;

	// 3. A thin obstacle: its far side drops within vault_max_depth.
	bool thin = false;
	Vector3 landing;
	if (vault && !p_in_air && l.height <= vault_max_height) {
		const Vector3 far = edge + inward * (vault_max_depth + 0.05f);
		PhysicsDirectSpaceState3D::RayParameters vq;
		vq.from = Vector3(far.x, top.y + 0.1f, far.z);
		vq.to = Vector3(far.x, feet.y - 1.0f, far.z);
		vq.exclude = exclude;
		vq.collision_mask = collision_mask;
		vq.hit_from_inside = true;
		PhysicsDirectSpaceState3D::RayResult vr;
		if (space->intersect_ray(vq, vr) && vr.normal != Vector3() && vr.position.y < top.y - 0.25f) {
			// The far face, from beyond it back towards the body.
			PhysicsDirectSpaceState3D::RayParameters bq;
			bq.from = Vector3(far.x, top.y - 0.06f, far.z);
			bq.to = Vector3(edge.x, top.y - 0.06f, edge.z);
			bq.exclude = exclude;
			bq.collision_mask = collision_mask;
			PhysicsDirectSpaceState3D::RayResult br;
			l.depth = space->intersect_ray(bq, br) ? MAX(0.0f, (br.position - edge).dot(inward)) : vault_max_depth;
			// The landing: beyond the far face, on whatever is under it.
			landing = edge + inward * (l.depth + radius + 0.3f);
			PhysicsDirectSpaceState3D::RayParameters lq;
			lq.from = Vector3(landing.x, top.y + 0.1f, landing.z);
			lq.to = Vector3(landing.x, feet.y - 1.5f, landing.z);
			lq.exclude = exclude;
			lq.collision_mask = collision_mask;
			lq.hit_from_inside = true;
			PhysicsDirectSpaceState3D::RayResult lr;
			if (space->intersect_ray(lq, lr) && lr.normal != Vector3() && lr.normal.y >= Math::cos(Math::deg_to_rad(max_ledge_slope))) {
				landing.y = lr.position.y;
				thin = true;
			}
		}
	}

	// 4. Room: on the top, straight up in front of the wall, over the edge (a capsule a little smaller than the body's,
	// so that touching is not blocking).
	const float cr = radius * 0.95f;
	const float ch = height - 0.04f;
	Vector3 top_feet = edge + inward * (radius + 0.12f);
	bool room = false;
	{
		PhysicsDirectSpaceState3D::RayParameters tq;
		tq.from = Vector3(top_feet.x, top.y + 0.5f, top_feet.z);
		tq.to = Vector3(top_feet.x, top.y - 0.5f, top_feet.z);
		tq.exclude = exclude;
		tq.collision_mask = collision_mask;
		tq.hit_from_inside = true;
		PhysicsDirectSpaceState3D::RayResult tr;
		// The same top (not the ground beyond a thin wall, not a step on it).
		if (space->intersect_ray(tq, tr) && tr.normal != Vector3() && tr.normal.y >= Math::cos(Math::deg_to_rad(max_ledge_slope)) && Math::abs(tr.position.y - top.y) < 0.25f) {
			top_feet.y = tr.position.y;
			// Milestone 152 (decision 0287): on a sloping top (a roof), the capsule's round end clear of the slope.
			room = _capsule_free(top_feet + UP * (0.03f + cr * (1.0f / tr.normal.y - 1.0f)), cr, ch, exclude);
		}
	}
	const Vector3 front = edge - inward * (radius + 0.03f);
	const bool lift = _capsule_free(Vector3(front.x, top.y + 0.03f, front.z), cr, ch, exclude);
	const Vector3 over = edge + inward * (radius * 0.5f);
	// (Over the edge on a sloping top: as high as the top is there, the round end clear of the slope.)
	const float over_y = top.y - (rr.normal.x * (over.x - top.x) + rr.normal.z * (over.z - top.z)) / rr.normal.y + cr * (1.0f / rr.normal.y - 1.0f);
	bool over_free = _capsule_free(Vector3(over.x, over_y + 0.03f, over.z), cr, ch, exclude);
	// Milestone 152 (decision 0289): from a hang, climbing from hold to hold (p_min_height given), over a parapet onto a
	// floor beyond it lower than its top: its far face within 0.6 m, the floor 0.3-1.6 m under the top, room for the body
	// standing there; over the parapet, room for the body bent going over (1.3 m: a roof over the terrace may come low).
	if (!room && lift && p_in_air && p_min_height >= 0.0f && _capsule_free(Vector3(over.x, over_y + 0.03f, over.z), cr, 1.3f, exclude)) {
		PhysicsDirectSpaceState3D::RayParameters oq;
		oq.from = Vector3(edge.x, top.y - 0.06f, edge.z) + inward * 0.65f;
		oq.to = Vector3(edge.x, top.y - 0.06f, edge.z);
		oq.exclude = exclude;
		oq.collision_mask = collision_mask;
		PhysicsDirectSpaceState3D::RayResult orr;
		if (space->intersect_ray(oq, orr) && flat(orr.normal).length() > 0.6f && flat(orr.normal).normalized().dot(inward) > 0.7f) {
			const float depth = MAX(0.0f, (orr.position - edge).dot(inward));
			Vector3 land = edge + inward * (depth + radius + 0.12f);
			PhysicsDirectSpaceState3D::RayParameters dq;
			dq.from = Vector3(land.x, top.y + 0.1f, land.z);
			dq.to = Vector3(land.x, top.y - 1.7f, land.z);
			dq.exclude = exclude;
			dq.collision_mask = collision_mask;
			dq.hit_from_inside = true;
			PhysicsDirectSpaceState3D::RayResult dr;
			if (space->intersect_ray(dq, dr) && dr.normal != Vector3() && dr.normal.y >= Math::cos(Math::deg_to_rad(max_ledge_slope)) && dr.position.y < top.y - 0.3f && dr.position.y > top.y - 1.6f) {
				land.y = dr.position.y;
				if (_capsule_free(land + UP * 0.03f, cr, ch, exclude)) {
					room = true;
					over_free = true;
					top_feet = land;
					l.drop = top.y - land.y;
					l.depth = depth;
				}
			}
		}
	}
	bool vault_ok = false;
	if (thin) {
		const Vector3 middle = edge + inward * (l.depth * 0.5f);
		vault_ok = lift && _capsule_free(Vector3(middle.x, top.y + 0.03f, middle.z), cr, ch, exclude) && _capsule_free(landing + UP * 0.03f, cr, ch, exclude);
	}
	const bool mantle_ok = room && lift && over_free;
	if (thin && vault_ok && (!mantle_ok || p_speed >= vault_min_speed)) {
		l.kind = KIND_VAULT;
		l.target = landing;
	} else if (mantle_ok) {
		l.kind = l.height <= low_max_height ? KIND_LOW : KIND_HIGH;
		l.target = top_feet;
	} else {
		l.kind = KIND_BLOCKED;
		l.reason = !lift ? "no room above" : (!room ? "no room on top" : "no room over the edge");
		l.target = top_feet;
	}
	// A ledge the body could walk under (a beam, a shelf over head height): the automatic mantle leaves it.
	if (!p_in_air && (l.kind == KIND_LOW || l.kind == KIND_HIGH)) {
		Dictionary body_data;
		body_data["radius"] = cr;
		body_data["height"] = ch;
		ps->shape_set_data(body_shape, body_data);
		body_shape_radius = -1.0f; // set here directly: _capsule_free() sets it again
		PhysicsDirectSpaceState3D::ShapeParameters bp;
		bp.shape_rid = body_shape;
		bp.transform = Transform3D(Basis(), feet + UP * (0.05f + ch * 0.5f));
		bp.motion = inward * (reach_distance + 0.1f);
		bp.exclude = exclude;
		bp.collision_mask = collision_mask;
		real_t bs = 1.0;
		real_t bu = 1.0;
		l.open_below = !space->cast_motion(bp, bs, bu) || bu >= 1.0;
	}
	return l;
}

// Milestone 153 (decision 0290): the clip of the mantle under way — hang_clip for one from a hang, where set.
const Ref<Animation> &FellowTraversal3D::_mantle_clip() const {
	if (mantle_from_hang && action != KIND_VAULT && hang_clip.is_valid()) {
		return hang_clip;
	}
	return clips[clip_slot(action)];
}

bool FellowTraversal3D::_start(const Ledge &p_ledge, float p_speed, bool p_from_hang) {
	CollisionObject3D *body = _get_body();
	if (!body || (p_ledge.kind != KIND_LOW && p_ledge.kind != KIND_HIGH && p_ledge.kind != KIND_VAULT)) {
		return false;
	}
	ledge = p_ledge;
	action = p_ledge.kind;
	mantle_from_hang = p_from_hang;
	start_xf = body->get_global_transform();
	start_feet = _feet_of(start_xf);
	entry_speed = p_speed;
	time = 0.0;
	const float h = MAX(ledge.height, 0.1f);
	switch (action) {
		case KIND_LOW:
			duration = low_duration * CLAMP(Math::sqrt(h / 1.0f), 0.85f, 1.2f);
			break;
		case KIND_HIGH:
			duration = high_duration * CLAMP(Math::sqrt(h / 1.8f), 0.85f, 1.15f);
			break;
		default:
			duration = vault_duration;
			break;
	}
	const Ref<Animation> &clip = _mantle_clip();
	if (clip.is_valid() && clip->get_length() > 0.05) {
		duration = clip->get_length();
	}
	if (ledge.drop > 0.0f && action != KIND_VAULT) {
		duration /= OVER_SPLIT; // decision 0289: the mantle, then over and down
	}
	_prepare_clip();
	// Milestone 459 (decision 0617): a clip warped to its hands' contact (decision 0616) whose rise to it is scaled up
	// (a ledge higher than its own) has that part played slower, by the square root of the scale: a jump twice as high
	// takes 1.4 times as long (its height goes as the square of its time), and its speed goes up by the square root,
	// not by the scale. Onto 2.3 m the high clip's jump had been 2.7 times as fast up: 6.9 m/s.
	clip_stretch = 1.0f;
	if (clip_contact > 0.0f && action != KIND_VAULT && ledge.drop <= 0.0f && clip_root.size() >= 2) {
		const float d_y = clip_root[clip_root.size() - 1].y;
		const float rc_y = _clip_root_at(clip_contact).y;
		const float rs_y = _clip_root_at(clip_contact_from).y;
		const float have = rc_y - rs_y;
		const float need = MAX(ledge.target.y - (d_y - rc_y), start_feet.y) - (start_feet.y + rs_y);
		if (d_y >= 0.1f && have > 0.05f && need > have) {
			clip_stretch = MIN(Math::sqrt(need / have), CONTACT_MAX_STRETCH);
			duration *= 1.0 + double((clip_contact - clip_contact_from) * (clip_stretch - 1.0f));
		}
	}
	// Milestone 205 (decision 0347): up from a hang, with climb_pull_speed, the clip's rise (scaled onto the ledge's) no
	// faster than a quarter more than that (the legs help as the knee comes over): played at its own 1.25 s onto the
	// roof's 1.9 m, the body had gone up at 2.5-3.3 m/s.
	if (mantle_from_hang && climb_pull_speed > 0.0f && action == KIND_HIGH && clip_root.size() >= 2 && ledge.drop <= 0.0f) {
		const float d_y = clip_root[clip_root.size() - 1].y;
		const Ref<Animation> &c = _mantle_clip();
		if (d_y > 0.1f && c.is_valid()) {
			float v_max = 0.0f;
			for (int k = 0; k + 1 < int(clip_root.size()); k++) {
				v_max = MAX(v_max, clip_root[k + 1].y - clip_root[k].y);
			}
			v_max /= float(clip_root_step);
			const float sv = MAX(0.0f, ledge.target.y - start_feet.y) / d_y;
			duration = MAX(duration, double(float(c->get_length()) * v_max * sv / (1.25f * climb_pull_speed)));
		}
	}
	const Vector3 scale = start_xf.basis.get_scale();
	if (align_to_wall) {
		end_basis = Basis::looking_at(ledge.inward, UP).scaled_local(scale);
	} else {
		end_basis = start_xf.basis;
	}
	// Milestone 466 (decision 0620): a vault clip with its hand's contact marked, its path warped onto the hand.
	vault_warp = action == KIND_VAULT && clip.is_valid() && clip_root.size() >= 2 && _vault_contact_for(clip);
	if (vault_warp) {
		const float w = smooth(vault_contact.contact / 0.3f); // (the body's turn to the wall, as it is turned each step)
		vault_basis = Basis(start_xf.basis.get_rotation_quaternion().slerp(end_basis.get_rotation_quaternion(), w)).scaled_local(scale);
	}
	const Node3D *collider = ObjectDB::get_instance<Node3D>(ledge.collider);
	collider_start = collider ? collider->get_global_transform() : Transform3D();
	active = true;
	global_stats.mantles[clip_slot(action)].increment();
	_update_hints(start_feet, ledge.edge, ledge.inward);
	emit_signal(SNAME("mantle_started"), int(action), _ledge_dict(ledge));
	return true;
}

void FellowTraversal3D::_prepare_clip() {
	clip_root.clear();
	clip_contact = -1.0f;
	clip_contact_from = 0.0f;
	const Ref<Animation> &clip = _mantle_clip();
	if (clip.is_null() || clip_root_bone == StringName()) {
		return;
	}
	// Milestone 458 (decision 0616): the hands' contact with the edge, marked on the clip (FellowMotionWarp3D's windows).
	if (clip->has_marker(SNAME("hands_end")) && clip->get_length() > 0.05) {
		const float len = float(clip->get_length());
		clip_contact = CLAMP(float(clip->get_marker_time(SNAME("hands_end"))) / len, 0.0f, 1.0f);
		if (clip->has_marker(SNAME("hands_start"))) {
			clip_contact_from = CLAMP(float(clip->get_marker_time(SNAME("hands_start"))) / len, 0.0f, clip_contact);
		}
		if (clip_contact <= clip_contact_from + 1e-3f) {
			clip_contact = -1.0f; // (no window before the contact)
		}
	}
	for (int i = 0; i < clip->get_track_count(); i++) {
		if (clip->track_get_type(i) != Animation::TYPE_POSITION_3D || StringName(clip->track_get_path(i).get_concatenated_subnames()) != clip_root_bone) {
			continue;
		}
		const int n = MAX(2, int(Math::ceil(clip->get_length() / clip_root_step)) + 1);
		Vector3 first;
		for (int k = 0; k < n; k++) {
			Vector3 p;
			clip->try_position_track_interpolate(i, MIN(k * clip_root_step, clip->get_length()), &p);
			if (k == 0) {
				first = p;
			}
			clip_root.push_back(p - first);
		}
		return;
	}
}

// Milestone 466 (decision 0620): the vault's planted hand — the place on the top the left hand takes (the pose's
// hint), and where the clip has it at its contact (worked out once a clip by the character's FellowTraversalPose3D).
Vector3 FellowTraversal3D::_vault_hold(const Vector3 &p_edge, const Vector3 &p_inward, float p_depth) const {
	const Vector3 left = UP.cross(p_inward).normalized();
	return p_edge + p_inward * MIN(p_depth * 0.5f, 0.25f) + left * 0.12f + UP * 0.02f;
}

bool FellowTraversal3D::_vault_contact_for(const Ref<Animation> &p_clip) {
	if (p_clip.is_null()) {
		return false;
	}
	if (vault_contact.clip == p_clip->get_instance_id()) {
		return vault_contact.ok;
	}
	vault_contact = VaultContact();
	vault_contact.clip = p_clip->get_instance_id();
	const float len = float(p_clip->get_length());
	CollisionObject3D *body = _get_body();
	if (!body || len <= 0.05f || clip_root_bone == StringName() || !p_clip->has_marker(SNAME("hands_end"))) {
		return false;
	}
	vault_contact.contact = CLAMP(float(p_clip->get_marker_time(SNAME("hands_end"))) / len, 0.0f, 1.0f);
	vault_contact.release = p_clip->has_marker(SNAME("hands_release")) ? CLAMP(float(p_clip->get_marker_time(SNAME("hands_release"))) / len, vault_contact.contact, 1.0f) : vault_contact.contact;
	// The clip's root: its way to the contact along its travel.
	int track = -1;
	for (int i = 0; i < p_clip->get_track_count(); i++) {
		if (p_clip->track_get_type(i) == Animation::TYPE_POSITION_3D && StringName(p_clip->track_get_path(i).get_concatenated_subnames()) == clip_root_bone) {
			track = i;
			break;
		}
	}
	if (track < 0) {
		return false;
	}
	Vector3 first;
	Vector3 at;
	Vector3 last;
	p_clip->try_position_track_interpolate(track, 0.0, &first);
	p_clip->try_position_track_interpolate(track, vault_contact.contact * len, &at);
	p_clip->try_position_track_interpolate(track, len, &last);
	const Vector3 travel = flat(last - first);
	if (travel.length() < 0.05f || vault_contact.contact <= 0.0f) {
		return false;
	}
	vault_contact.way = flat(at - first).dot(travel.normalized());
	// The left hand at the contact, from the body's origin, in its frame: by the pose node that poses this character.
	TypedArray<Node> poses = body->find_children("*", "FellowTraversalPose3D", true, false);
	for (int i = 0; i < poses.size(); i++) {
		FellowTraversalPose3D *pose = Object::cast_to<FellowTraversalPose3D>(poses[i]);
		Vector3 hand;
		if (pose && pose->get_traversal() == this && pose->get_clip_hand(p_clip, vault_contact.contact * len, 0, clip_root_bone, hand)) {
			vault_contact.hand = body->get_global_transform().affine_inverse().xform(hand);
			vault_contact.ok = true;
			break;
		}
	}
	return vault_contact.ok;
}

// Not yet: running at a vault from farther than the clip starts from its hand's place on the top (the body keeps
// running in until it is there, within half a step). Started 0.8 m from the wall's face, the rooftops' clip (made to
// start about 0.45 m from it) had its hand there 0.35-0.5 m short of the top.
bool FellowTraversal3D::_vault_early(const Ledge &p_ledge, const Vector3 &p_velocity) {
	if (p_ledge.kind != KIND_VAULT || !_vault_contact_for(clips[clip_slot(KIND_VAULT)])) {
		return false;
	}
	CollisionObject3D *body = _get_body();
	const Vector3 in = flat(p_ledge.inward).normalized();
	const float approach = flat(p_velocity).dot(in);
	if (!body || in == Vector3() || approach < 0.5f) {
		return false;
	}
	const Transform3D xf = body->get_global_transform();
	const Basis facing = Basis::looking_at(in, UP).scaled_local(xf.basis.get_scale());
	const float want = facing.xform(vault_contact.hand).dot(in) + vault_contact.way;
	const float have = flat(_vault_hold(p_ledge.edge, in, p_ledge.depth) - _feet_of(xf)).dot(in);
	const double dt = 1.0 / MAX(1, Engine::get_singleton()->get_physics_ticks_per_second());
	return have - want > approach * float(dt) * 0.5f;
}

// The vault's path: the clip's root's way and rise, up to the hand's contact onto where the body is with the clip's hand
// on its place on the top, the clip's own while the hand is planted, after its release onto the landing — each part
// scaled where the clip moves (over 5 cm, by up to CONTACT_MAX_SCALE), else the difference spread over its time; to the
// side, the difference eased in and out. The body's capsule goes through the top's corner where the clip's legs tuck
// over it (the traversal places the body: nothing collides).
Vector3 FellowTraversal3D::_path_vault(double p_t, const Vector3 &p_edge, const Vector3 &p_inward, const Vector3 &p_target) const {
	const Vector3 p0 = start_feet;
	const Vector3 in = flat(p_inward).normalized();
	const Vector3 left = UP.cross(in).normalized();
	const Vector3 at_contact = _vault_hold(p_edge, in, ledge.depth) - vault_basis.xform(vault_contact.hand);
	const Vector3 fwd = flat(clip_root[clip_root.size() - 1]).normalized();
	auto way = [&](float p_share) { return flat(_clip_root_at(p_share)).dot(fwd); };
	auto rise = [&](float p_share) { return _clip_root_at(p_share).y; };
	auto mapped = [](float p_now, float p_from, float p_to, float p_goal_from, float p_goal_to, float p_u) -> float {
		const float have = p_to - p_from;
		const float need = p_goal_to - p_goal_from;
		if (Math::abs(have) > 0.05f && need / have >= 0.0f && need / have <= CONTACT_MAX_SCALE) {
			return p_goal_from + (p_now - p_from) * (need / have);
		}
		return p_goal_from + (p_now - p_from) + (need - have) * smooth(p_u);
	};
	const float t = CLAMP(float(p_t), 0.0f, 1.0f);
	const float tc = vault_contact.contact;
	const float tr = MAX(vault_contact.release, tc);
	const float s_c = flat(at_contact - p0).dot(in);
	const float l_c = flat(at_contact - p0).dot(left);
	float s;
	float l;
	float y;
	if (t <= tc) {
		const float u = t / MAX(tc, 1e-3f);
		s = mapped(way(t), 0.0f, way(tc), 0.0f, s_c, u);
		y = mapped(rise(t), 0.0f, rise(tc), p0.y, at_contact.y, u);
		l = l_c * smooth(u);
	} else if (t <= tr) {
		s = s_c + way(t) - way(tc);
		y = at_contact.y + rise(t) - rise(tc);
		l = l_c;
	} else {
		const float u = (t - tr) / MAX(1.0f - tr, 1e-3f);
		const float s_r = s_c + way(tr) - way(tc);
		const float y_r = at_contact.y + rise(tr) - rise(tc);
		// (on as the clip lands, beyond the traversal's landing when the clip's is farther: its way scaled down, the body
		// had come down onto the wall's far edge)
		s = mapped(way(t), way(tr), way(1.0f), s_r, MAX(flat(p_target - p0).dot(in), s_r + way(1.0f) - way(tr)), u);
		y = mapped(rise(t), rise(tr), rise(1.0f), y_r, p_target.y, u);
		l = l_c + (flat(p_target - p0).dot(left) - l_c) * smooth(u);
	}
	Vector3 p = flat(p0) + in * s + left * l;
	p.y = y;
	return p;
}

// Milestone 459 (decision 0617): the clip's share at a share of the mantle's time, its window to the hands' contact
// played clip_stretch times as long.
float FellowTraversal3D::_clip_share(float p_progress) const {
	if (clip_stretch == 1.0f || clip_contact <= 0.0f) {
		return p_progress;
	}
	const float win = clip_contact - clip_contact_from;
	const float tau = p_progress * (1.0f + win * (clip_stretch - 1.0f));
	if (tau <= clip_contact_from) {
		return tau;
	}
	if (tau <= clip_contact_from + win * clip_stretch) {
		return clip_contact_from + (tau - clip_contact_from) / clip_stretch;
	}
	return MIN(1.0f, tau - win * (clip_stretch - 1.0f));
}

Vector3 FellowTraversal3D::_clip_root_at(float p_share) const {
	if (clip_root.size() < 2) {
		return Vector3();
	}
	const float f = CLAMP(p_share, 0.0f, 1.0f) * float(clip_root.size() - 1);
	const int i = MIN(int(f), int(clip_root.size()) - 2);
	return clip_root[i].lerp(clip_root[i + 1], f - float(i));
}

// The feet along the mantle (procedural): to the wall's face, up to the top's height (no farther than the face until
// above it), then onto the top; a vault keeps going over the obstacle and down beyond it. A clip with root motion gives
// the path instead, its rise and its advance scaled onto the ledge.
Vector3 FellowTraversal3D::_path(double p_t, const Vector3 &p_edge, const Vector3 &p_inward, const Vector3 &p_target) const {
	if (ledge.drop <= 0.0f || action == KIND_VAULT) {
		return _path_mantle(p_t, p_edge, p_inward, p_target);
	}
	// Milestone 152 (decision 0289): over a parapet — the mantle onto its top's middle, then on over its far side (past it
	// by the body's radius) and down onto the floor, with a little hop.
	const Vector3 on_top = Vector3(p_edge.x, p_edge.y, p_edge.z) + p_inward * (ledge.depth * 0.5f);
	const float t = float(p_t);
	if (t <= OVER_SPLIT) {
		return _path_mantle(t / OVER_SPLIT, p_edge, p_inward, on_top);
	}
	const float u = (t - OVER_SPLIT) / (1.0f - OVER_SPLIT);
	const float along = smooth(MIN(1.0f, u * 1.5f));
	const float down = smooth(CLAMP((u - 0.35f) / 0.65f, 0.0f, 1.0f));
	Vector3 p = on_top.lerp(p_target, along);
	p.y = Math::lerp(on_top.y, p_target.y, down) + 0.1f * Math::sin(MIN(1.0f, u * 1.6f) * float(Math::PI));
	return p;
}

Vector3 FellowTraversal3D::_path_mantle(double p_t, const Vector3 &p_edge, const Vector3 &p_inward, const Vector3 &p_target) const {
	if (action == KIND_VAULT && vault_warp) {
		return _path_vault(p_t, p_edge, p_inward, p_target);
	}
	const float t = float(p_t);
	const Vector3 p0 = start_feet;
	const float s0 = flat(p_edge - p0).dot(p_inward);
	// (Milestone 151: from a hang standing out from the edge, as far out until over the top: past the hold below it.)
	const float wall_s = MAX(0.0f, s0 - radius - 0.03f - ledge.out);
	const float end_s = flat(p_target - p0).dot(p_inward);
	const Vector3 lateral = flat(p_target - p0) - p_inward * end_s;
	const float clear = 0.04f;
	const float y_top = p_edge.y + clear;

	if (clip_root.size() >= 2) {
		const Vector3 d = clip_root[clip_root.size() - 1];
		const Vector3 dh = flat(d);
		if (dh.length() > 0.05f) {
			float rise_max = 0.0f;
			for (const Vector3 &r : clip_root) {
				rise_max = MAX(rise_max, r.y);
			}
			const float ts = _clip_share(t); // (milestone 459: the clip's share, its window slowed)
			const float f = ts * float(clip_root.size() - 1);
			const int i = MIN(int(f), int(clip_root.size()) - 2);
			const Vector3 r = clip_root[i].lerp(clip_root[i + 1], f - float(i));
			const Vector3 fwd = dh.normalized();
			const float sh = end_s / dh.length();
			float sv;
			if (action == KIND_VAULT || d.y < 0.1f) {
				sv = (y_top - p0.y) / MAX(rise_max, 0.1f);
			} else {
				sv = (p_target.y - p0.y) / d.y;
			}
			// Milestone 458 (decision 0616): a clip with its hands' contact marked (hands_end) warped by that window, as
			// FellowMotionWarp3D does — up to the contact its rise goes onto the way to where the clip has the feet when
			// its hands take the edge (that far under the top); after it the pull-up as the clip has it (scaled only
			// where that would have put the feet under where they started). With one scale over the whole clip, the
			// hands met the edge at the clip's moment only at the clip's own height.
			const bool windowed = clip_contact > 0.0f && action != KIND_VAULT && d.y >= 0.1f;
			float rc_y = 0.0f;
			float rs_y = 0.0f;
			float y_c = 0.0f;
			float k_after = 1.0f;
			float k_in = 1.0f;
			bool spread = false;
			if (windowed) {
				rc_y = _clip_root_at(clip_contact).y;
				rs_y = _clip_root_at(clip_contact_from).y;
				y_c = MAX(p_target.y - (d.y - rc_y), p0.y);
				k_after = (p_target.y - y_c) / MAX(d.y - rc_y, 1e-3f);
				const float need = y_c - (p0.y + rs_y);
				const float have = rc_y - rs_y;
				spread = Math::abs(have) < 0.05f || need / have < 0.0f || need / have > CONTACT_MAX_SCALE;
				k_in = spread ? 1.0f : need / have;
			}
			auto rise_at = [&](float p_ry, float p_share) -> float {
				if (!windowed) {
					return p0.y + p_ry * sv;
				}
				if (p_share >= clip_contact) {
					return y_c + (p_ry - rc_y) * k_after;
				}
				if (p_share <= clip_contact_from) {
					return p0.y + p_ry;
				}
				if (!spread) {
					return p0.y + rs_y + (p_ry - rs_y) * k_in;
				}
				const float u = (p_share - clip_contact_from) / (clip_contact - clip_contact_from);
				return p0.y + p_ry + (y_c - p0.y - rc_y) * u;
			};
			const float y = rise_at(r.y, ts);
			// The way along the ground likewise: by the contact where the clip's root then is short of its end (the body
			// held off the wall's face, below), after it the clip's way on (scaled only where that would be behind where
			// the body started). With one scale, the body was at the contact a tenth of the way to the wall.
			float wc_clip = 0.0f;
			float ws_clip = 0.0f;
			float w_c = 0.0f;
			float kw_after = 1.0f;
			float kw_in = 1.0f;
			bool w_spread = false;
			const float d_way = dh.length();
			if (windowed) {
				wc_clip = flat(_clip_root_at(clip_contact)).dot(fwd);
				ws_clip = flat(_clip_root_at(clip_contact_from)).dot(fwd);
				w_c = CLAMP(end_s - (d_way - wc_clip), 0.0f, end_s);
				kw_after = (end_s - w_c) / MAX(d_way - wc_clip, 1e-3f);
				const float need = w_c - ws_clip;
				const float have = wc_clip - ws_clip;
				w_spread = Math::abs(have) < 0.05f || need / have < 0.0f || need / have > CONTACT_MAX_SCALE;
				kw_in = w_spread ? 1.0f : need / have;
			}
			auto way_at = [&](const Vector3 &p_r, float p_share) -> float {
				const float w = flat(p_r).dot(fwd);
				if (!windowed) {
					return w * sh;
				}
				if (p_share >= clip_contact) {
					return w_c + (w - wc_clip) * kw_after;
				}
				if (p_share <= clip_contact_from) {
					return w;
				}
				if (!w_spread) {
					return ws_clip + (w - ws_clip) * kw_in;
				}
				const float u = (p_share - clip_contact_from) / (clip_contact - clip_contact_from);
				return w + (w_c - wc_clip) * u;
			};
			// Not into the wall before the feet are nearly over the top (a clip that leans in early, scaled onto a higher
			// ledge). Milestone 195 (decision 0337): the hold had lasted until the clip's root was over the top (its rise
			// scaled onto the ledge reaches the top only at its end on a step up: the fountain's rim, 0.75 m) and was let
			// go over 18 % of the mantle (decision 0296) — the body went 0.7 m across the rim in a tenth of a second at
			// 9.7 m/s. Now held until the feet are within MANTLE_CROSS of the top; the hold eased in (a smooth minimum of the
			// clip's way and the wall's), and let go by blending back into the clip's way from no speed, over as long as
			// the way it has to make up takes at MANTLE_CATCH_UP more than the clip's own speed (the rest of the mantle at
			// most).
			const int n = int(clip_root.size());
			const float rise = MAX(0.0f, y_top - p0.y);
			const float y_cross = y_top - 0.01f - MIN(MANTLE_CROSS * rise, MANTLE_CROSS_MAX);
			int last_held = -1;
			// (milestone 197: only up to the root's highest — a vault's root comes down again and steps on after its
			// landing: a step up there had held the body at the wall through the whole vault)
			int top_k = 0;
			for (int k = 1; k < n; k++) {
				if (clip_root[k].y > clip_root[top_k].y) {
					top_k = k;
				}
			}
			for (int k = MIN(n - 2, top_k); k >= 0; k--) {
				const float yk = rise_at(clip_root[k].y, float(k) / float(n - 1));
				if (yk < y_cross && clip_root[k].y < rise_max * 0.98f && clip_root[k + 1].y >= clip_root[k].y) {
					last_held = k;
					break;
				}
			}
			const float way = way_at(r, ts);
			// (held: the clip's way less a soft ramp of how far it is past the wall's — none far short of it, all of it far
			// past — less the ramp's value at the start, so that it starts where the body is: past the wall's by that, a few
			// millimetres at most)
			const float ease = MIN(MANTLE_EASE, 0.25f * wall_s);
			auto ramp = [&](float p_x) {
				return 0.5f * (p_x + Math::sqrt(p_x * p_x + ease * ease));
			};
			const float ramp0 = ramp(-wall_s);
			auto held = [&](float p_way) {
				return p_way - MAX(0.0f, ramp(p_way - wall_s) - ramp0);
			};
			float s = way;
			if (last_held >= 0) {
				const float t_rel = float(last_held + 1) / float(n - 1);
				if (ts < t_rel) {
					s = held(way);
				} else {
					const float way_rel = way_at(clip_root[last_held + 1], float(last_held + 1) / float(n - 1));
					const float behind = way_rel - held(way_rel);
					const double part = MAX(0.05, (ledge.drop > 0.0f && action != KIND_VAULT) ? duration * OVER_SPLIT : duration);
					// (smoothstep's steepest is 1.5 times its mean)
					const float span = CLAMP(float(1.5 * behind / (MANTLE_CATCH_UP * part)), 1e-3f, MAX(1e-3f, 1.0f - t_rel));
					s = Math::lerp(held(way), way, smooth((ts - t_rel) / span));
				}
			}
			Vector3 p = flat(p0) + p_inward * s + lateral * smooth(t);
			p.y = y;
			return p;
		}
	}

	float s;
	float y;
	if (action == KIND_VAULT) {
		const float t_up = 0.32f;
		const float s_far = s0 + ledge.depth + radius + 0.02f;
		if (t < t_up) {
			s = wall_s * smooth(t / t_up);
			y = p0.y + (y_top - p0.y) * smooth(t / t_up);
		} else {
			const float u = (t - t_up) / (1.0f - t_up);
			s = wall_s + (end_s - wall_s) * u;
			const float t_over = t_up + CLAMP((s_far - wall_s) / MAX(end_s - wall_s, 1e-3f), 0.0f, 1.0f) * (1.0f - t_up);
			if (t < t_over || t_over >= 0.999f) {
				y = y_top;
			} else {
				const float v = (t - t_over) / (1.0f - t_over);
				y = y_top + (p_target.y - y_top) * v * v;
			}
		}
	} else {
		const float t1 = action == KIND_HIGH ? 0.62f : 0.55f;
		if (t < t1) {
			const float u = t / t1;
			s = wall_s * smooth(u / 0.4f);
			y = p0.y + (y_top - p0.y) * smooth(u);
			if (ledge.face_lean > 0.0f) {
				// Milestone 148 (decision 0276): a face leaning back from the body (a slab climbed) is nearer lower
				// down: the capsule's lower end kept off it as it rises.
				const float face_s = s0 - ledge.face_lean * MAX(0.0f, y_top - (y + radius));
				s = MIN(s, MAX(0.0f, face_s - radius - 0.03f));
			}
		} else {
			const float u = smooth((t - t1) / (1.0f - t1));
			s = wall_s + (end_s - wall_s) * u;
			y = y_top + (p_target.y - y_top) * u;
		}
	}
	Vector3 p = flat(p0) + p_inward * s + lateral * smooth(t);
	p.y = y;
	if (action != KIND_VAULT && t >= (action == KIND_HIGH ? 0.62f : 0.55f) && ledge.top_normal.y > 0.5f) {
		// Milestone 148 (decision 0276): over a sloping top, the capsule's lower end kept on its plane, not into it.
		const Vector3 nt = ledge.top_normal;
		const float plane_y = p_edge.y - (nt.x * (p.x - p_edge.x) + nt.z * (p.z - p_edge.z)) / nt.y;
		p.y = MAX(p.y, plane_y + radius / nt.y - radius);
	}
	return p;
}

// What the body's pose follows this frame: the hands on the edge, the feet on the wall's face or the top, the torso
// tipped towards the wall (windows of the mantle's progress, per kind).
void FellowTraversal3D::_update_hints(const Vector3 &p_feet, const Vector3 &p_edge, const Vector3 &p_inward) {
	float t = float(CLAMP(time / duration, 0.0, 1.0));
	if (ledge.drop > 0.0f && action != KIND_VAULT) {
		t = MIN(1.0f, t / OVER_SPLIT); // decision 0289: the clip and the pose over the mantle's part
	}
	t = _clip_share(t); // (milestone 459: the clip's time; the pose's windows kept on it)
	hints.active = active;
	hints.kind = action;
	hints.progress = t;
	hints.inward = p_inward;
	hints.body_offset = Vector3();
	hints.left = UP.cross(p_inward).normalized();
	// Milestone 154 (decision 0293): over the top, where the body goes.
	hints.look = p_edge + p_inward * 0.8f + UP * 0.1f;
	hints.look_weight = 1.0f;
	const Vector3 left = hints.left;
	const float ankle = 0.08f;
	hints.hand[0] = p_edge + left * 0.22f + p_inward * HOLD_IN + UP * HOLD_UP;
	hints.hand[1] = p_edge - left * 0.22f + p_inward * HOLD_IN + UP * HOLD_UP;
	const Vector3 on_top = p_edge + p_inward * 0.2f + UP * ankle;
	const Vector3 on_wall = p_edge - p_inward * 0.1f;
	// How far the hips may hang below the capsule's place (the arms reaching the edge, the legs against the wall's
	// face): no lower than the body has risen, none once it moves over the top.
	const float rise = MAX(0.0f, p_feet.y - start_feet.y);
	hints.foot_follow[0] = hints.foot_follow[1] = 1.0f;
	switch (action) {
		case KIND_LOW: {
			hints.hand_weight[0] = hints.hand_weight[1] = window(t, 0.04f, 0.24f, 0.7f, 0.88f);
			hints.lean = 0.45f * window(t, 0.2f, 0.5f, 0.8f, 1.0f);
			hints.hips_drop = MIN(rise, 0.6f) * (1.0f - smooth((t - 0.5f) / 0.12f));
			// The right foot steps onto the top, the left tucks against the wall.
			hints.foot[1] = on_top - left * 0.12f;
			hints.foot_weight[1] = window(t, 0.45f, 0.6f, 0.85f, 0.97f);
			hints.foot_follow[1] = 0.0f;
			hints.foot[0] = Vector3(on_wall.x, p_feet.y + 0.3f, on_wall.z) + left * 0.12f;
			hints.foot_weight[0] = window(t, 0.2f, 0.36f, 0.6f, 0.82f);
		} break;
		case KIND_HIGH: {
			hints.hand_weight[0] = hints.hand_weight[1] = window(t, 0.0f, 0.16f, 0.78f, 0.92f);
			hints.lean = 0.5f * window(t, 0.4f, 0.62f, 0.85f, 1.0f);
			hints.hips_drop = MIN(rise, 0.9f) * (1.0f - smooth((t - 0.56f) / 0.12f));
			// Both feet against the wall while pulling up, then the right onto the top.
			const float to_top = smooth((t - 0.56f) / 0.12f);
			Vector3 wall_r = Vector3(on_wall.x, p_feet.y + 0.35f, on_wall.z) - left * 0.12f;
			Vector3 wall_l = Vector3(on_wall.x, p_feet.y + 0.3f, on_wall.z) + left * 0.12f;
			if (mantle_from_hang && climb_pull_speed > 0.0f) {
				// Milestone 205 (decision 0347): up from a hang — the hips let go of the arms' reach over the pull and
				// the press (at once, as the clip's knee came over the top, they had jumped 0.4 m in 0.15 s); the feet on
				// the wall found under the edge, or hanging free under the body where there is none (an eave: the wall
				// 0.5 m in under it — braced at the edge's face, they had stood on nothing).
				hints.hips_drop = MIN(rise, 0.9f) * (1.0f - smooth((t - 0.4f) / 0.32f));
				float found_r = 0.0f;
				float found_l = 0.0f;
				const Vector3 free_r = p_feet + UP * 0.1f + p_inward * 0.08f - left * 0.12f;
				const Vector3 free_l = p_feet + UP * 0.06f + p_inward * 0.04f + left * 0.12f;
				wall_r = _hang_foot(1, p_feet, p_inward, p_feet.y + 0.35f, free_r, nullptr, &found_r);
				wall_l = _hang_foot(0, p_feet, p_inward, p_feet.y + 0.3f, free_l, nullptr, &found_l);
			}
			hints.foot[1] = wall_r.lerp(on_top - left * 0.12f, to_top);
			hints.foot_follow[1] = 1.0f - to_top;
			hints.foot_weight[1] = window(t, 0.08f, 0.22f, 0.84f, 0.98f);
			hints.foot[0] = wall_l;
			hints.foot_weight[0] = window(t, 0.1f, 0.24f, 0.55f, 0.75f);
		} break;
		case KIND_VAULT: {
			// One hand planted on the top, the legs swung over tucked.
			hints.hand[0] = _vault_hold(p_edge, p_inward, ledge.depth);
			hints.hand_weight[0] = window(t, 0.08f, 0.26f, 0.48f, 0.64f);
			if (vault_warp) {
				// (milestone 467: planted from the clip's contact to its release, eased in and out over 0.15 of the vault)
				hints.hand_weight[0] = window(t, vault_contact.contact - 0.15f, vault_contact.contact, vault_contact.release, vault_contact.release + 0.15f);
			}
			hints.hand_weight[1] = 0.0f;
			hints.lean = 0.3f * window(t, 0.15f, 0.35f, 0.55f, 0.8f);
			hints.hips_drop = MIN(rise, 0.45f) * window(t, 0.1f, 0.3f, 0.6f, 0.85f);
			for (int s = 0; s < 2; s++) {
				hints.foot[s] = p_feet + UP * 0.45f + p_inward * 0.15f + left * (s == 0 ? 0.1f : -0.1f);
				hints.foot_weight[s] = window(t, 0.22f, 0.38f, 0.58f, 0.78f);
			}
		} break;
		default:
			hints.hips_drop = 0.0f;
			break;
	}
	const Ref<Animation> &clip = _mantle_clip();
	if (clip.is_valid() && active) {
		hints.clip = clip;
		hints.clip_time = t * clip->get_length();
		hints.clip_root_bone = clip_root_bone;
		Vector3 r;
		if (clip_root.size() >= 2) {
			const float f = t * float(clip_root.size() - 1);
			const int i = MIN(int(f), int(clip_root.size()) - 2);
			r = clip_root[i].lerp(clip_root[i + 1], f - float(i));
		}
		hints.clip_root_offset = r;
	} else {
		hints.clip.unref();
	}
}

// Milestone 198 (decision 0340): a clip's hips p_z over their start (its rise p_reach) as a leap's of p_rise: the slope
// eased from 1 to the scale over the first LEAP_EASE_IN of the clip's way, back to 1 over its last LEAP_EASE_OUT (and 1
// below the start and past the end).
float FellowTraversal3D::_leap_rise(float p_z, float p_reach, float p_rise) {
	float m0 = LEAP_EASE_IN;
	float m1 = LEAP_EASE_OUT;
	if (m0 + m1 > 0.9f * p_reach) {
		const float k = 0.9f * p_reach / (m0 + m1);
		m0 *= k;
		m1 *= k;
	}
	const float scale = 1.0f + (p_rise - p_reach) / MAX(p_reach - 0.5f * (m0 + m1), 1e-3f);
	// The integral of the scale's ramp (0 to 1 and back) up to p_z.
	float g;
	if (p_z <= 0.0f) {
		g = 0.0f;
	} else if (p_z <= m0) {
		const float t = p_z / m0;
		g = m0 * (t * t * t - 0.5f * t * t * t * t);
	} else if (p_z <= p_reach - m1) {
		g = 0.5f * m0 + (p_z - m0);
	} else if (p_z <= p_reach) {
		const float t = (p_z - (p_reach - m1)) / m1;
		g = 0.5f * m0 + (p_reach - m1 - m0) + m1 * (t - (t * t * t - 0.5f * t * t * t * t));
	} else {
		g = p_reach - 0.5f * (m0 + m1);
	}
	return p_z + (scale - 1.0f) * g;
}

float FellowTraversal3D::_sample(const LocalVector<float> &p_values, float p_u) {
	const int n = int(p_values.size());
	if (n == 0) {
		return 0.0f;
	}
	if (n == 1) {
		return p_values[0];
	}
	const float f = CLAMP(p_u, 0.0f, 1.0f) * float(n - 1);
	const int i = MIN(int(f), n - 2);
	return Math::lerp(p_values[i], p_values[i + 1], f - float(i));
}

void FellowTraversal3D::set_leap_timing(LeapKind p_kind, float p_time, float p_reach, const PackedFloat32Array &p_progress, const PackedFloat32Array &p_lift, const Vector4 &p_hands) {
	ERR_FAIL_INDEX(int(p_kind), 2);
	LeapTiming &l = leap_timing[p_kind];
	l.time = MAX(0.0f, p_time);
	l.reach = MAX(0.05f, p_reach);
	l.progress.clear();
	l.lift.clear();
	for (int i = 0; i < p_progress.size(); i++) {
		l.progress.push_back(p_progress[i]);
	}
	for (int i = 0; i < p_lift.size(); i++) {
		l.lift.push_back(p_lift[i]);
	}
	l.hands = Vector4(CLAMP(p_hands.x, 0.0f, 1.0f), CLAMP(p_hands.y, 0.0f, 1.0f), CLAMP(p_hands.z, 0.0f, 1.0f), CLAMP(p_hands.w, 0.0f, 1.0f));
}

void FellowTraversal3D::clear_leap_timing(LeapKind p_kind) {
	ERR_FAIL_INDEX(int(p_kind), 2);
	leap_timing[p_kind] = LeapTiming();
}

bool FellowTraversal3D::has_leap_timing(LeapKind p_kind) const {
	ERR_FAIL_INDEX_V(int(p_kind), 2, false);
	return leap_timing[p_kind].time > 0.0f && leap_timing[p_kind].progress.size() >= 2;
}

// Milestone 200 (decision 0342): a share of the clip's time as the ballistic leap's share of the move — its push (to the
// last hand's let-go) over the dip and the push, its flight (to the catch) over the flight, the rest over the settle.
float FellowTraversal3D::_leap_clip_to_move(float p_f) const {
	const float f0 = transfer.b_clip_release;
	const float f1 = transfer.b_clip_catch;
	if (p_f <= f0) {
		return f0 > 0.0f ? p_f / f0 * transfer.b_release : 0.0f;
	}
	if (p_f <= f1) {
		return transfer.b_release + (p_f - f0) / MAX(f1 - f0, 1e-4f) * (transfer.b_catch - transfer.b_release);
	}
	return transfer.b_catch + (p_f - f1) / MAX(1.0f - f1, 1e-4f) * (1.0f - transfer.b_catch);
}

PackedFloat32Array FellowTraversal3D::get_leap_phases() const {
	PackedFloat32Array r;
	if (transfer.active && transfer.ballistic) {
		r.push_back(transfer.b_clip_release);
		r.push_back(transfer.b_release);
		r.push_back(transfer.b_clip_catch);
		r.push_back(transfer.b_catch);
	}
	return r;
}

void FellowTraversal3D::_step(double p_delta) {
	// (milestone 203: the move's own bends only from the move that sets them, this tick)
	hints.hand_pole_weight[0] = hints.hand_pole_weight[1] = 0.0f;
	hints.foot_pole_weight[0] = hints.foot_pole_weight[1] = 0.0f;
	hints.sole_weight[0] = hints.sole_weight[1] = 0.0f;
	hints.hips_hold_weight = 0.0f;
	const uint64_t t0 = OS::get_singleton()->get_ticks_usec();
	_step_body(p_delta);
	// Milestone 204 (decision 0346): a foot on the wall moves in and out from it (the stone under it stepping out — a
	// ledge's lip, a cornice) no faster than FOOT_DEPTH_SPEED: at once, a cornice's 12 cm had swung the knee over in a
	// frame (2,000 °/s). Not across a turn of the wall (a corner: the depth is another wall's).
	const Vector3 in = hints.inward.length_squared() > 1e-6f ? hints.inward.normalized() : Vector3();
	const bool same_wall = in != Vector3() && foot_depth_in != Vector3() && in.dot(foot_depth_in) > 0.996f;
	for (int s = 0; s < 2; s++) {
		if (hints.active && hints.kind == KIND_HANG && hints.foot_weight[s] > 0.0f && in != Vector3()) {
			const float depth = hints.foot[s].dot(in);
			if (foot_depth_valid[s] && same_wall && p_delta > 0.0) {
				const float step = FOOT_DEPTH_SPEED * float(p_delta);
				const float d = CLAMP(depth, foot_depth[s] - step, foot_depth[s] + step);
				hints.foot[s] += in * (d - depth);
				foot_depth[s] = d;
			} else {
				foot_depth[s] = depth;
				foot_depth_valid[s] = true;
			}
		} else {
			foot_depth_valid[s] = false;
		}
	}
	foot_depth_in = in;
	global_stats.steps.increment();
	global_stats.step_usec.add(OS::get_singleton()->get_ticks_usec() - t0);
}

void FellowTraversal3D::_step_body(double p_delta) {
	if (action == KIND_HANG) {
		_step_hang(p_delta);
		return;
	}
	if (action == KIND_LADDER) {
		_step_ladder(p_delta);
		return;
	}
	if (action == KIND_CLIMB) {
		_step_climb(p_delta);
		return;
	}
	CollisionObject3D *body = _get_body();
	if (!body) {
		_finish(true);
		return;
	}
	time += p_delta;
	const double t = MIN(time / duration, 1.0);
	// A moving collider (a platform) carries the ledge.
	Vector3 edge = ledge.edge;
	Vector3 inward = ledge.inward;
	Vector3 target = ledge.target;
	if (const Node3D *collider = ObjectDB::get_instance<Node3D>(ledge.collider)) {
		const Transform3D delta = collider->get_global_transform() * collider_start.affine_inverse();
		if (!delta.is_equal_approx(Transform3D())) {
			edge = delta.xform(edge);
			target = delta.xform(target);
			const Vector3 i = flat(delta.basis.xform(inward));
			inward = i.length() > 1e-4f ? i.normalized() : inward;
		}
	}
	const Vector3 feet = _path(t, edge, inward, target);
	const float w = smooth(float(t) / 0.3f);
	const Quaternion q = start_xf.basis.get_rotation_quaternion().slerp(end_basis.get_rotation_quaternion(), w);
	const Basis basis = Basis(q).scaled_local(start_xf.basis.get_scale());
	const Transform3D xf = _body_at(feet, basis);
	const Vector3 previous = body->get_global_position();
	body->set_global_transform(xf);
	if (CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(body)) {
		cb->set_velocity(p_delta > 0.0 ? (xf.origin - previous) / p_delta : Vector3());
	}
	_update_hints(feet, edge, inward);
	if (t >= 1.0) {
		_finish(false);
	}
}

void FellowTraversal3D::_finish(bool p_cancelled) {
	const Kind done = action;
	active = false;
	hints.active = false;
	hints.hand_weight[0] = hints.hand_weight[1] = 0.0f;
	hints.hand_grip[0] = hints.hand_grip[1] = 0.0f;
	hints.look_weight = 0.0f;
	hints.foot_weight[0] = hints.foot_weight[1] = 0.0f;
	hints.lean = 0.0f;
	hints.hips_drop = 0.0f;
	hints.body_offset = Vector3();
	hints.clip.unref();
	cooldown = 0.25;
	if (CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(_get_body())) {
		float speed = done == KIND_VAULT ? MAX(entry_speed, exit_speed) : exit_speed;
		// Milestone 205 (decision 0347): up from a hang (with climb_pull_speed), on at the climb's own pace — it ends
		// standing: given exit_speed at once, the body had lurched on up the roof at 1.5 m/s.
		if (mantle_from_hang && climb_pull_speed > 0.0f) {
			speed = MIN(speed, MAX(0.0f, flat(cb->get_velocity()).dot(ledge.inward)));
		}
		cb->set_velocity(p_cancelled ? Vector3() : ledge.inward * speed);
	}
	if (p_cancelled) {
		emit_signal(SNAME("mantle_cancelled"), int(done));
	} else {
		emit_signal(SNAME("mantle_finished"), int(done));
	}
}

void FellowTraversal3D::cancel() {
	if (aim.active) {
		_cancel_aim();
	}
	if (!active) {
		return;
	}
	if (action == KIND_HANG) {
		_end_hang(false);
	} else if (action == KIND_LADDER) {
		_end_ladder(false, Vector3());
	} else if (action == KIND_CLIMB) {
		_end_climb(false, Vector3());
	} else {
		_finish(true);
	}
}

// Milestone 75: the body placed (its feet, facing p_facing: horizontal), its velocity the move's.
void FellowTraversal3D::_place(CollisionObject3D *p_body, const Vector3 &p_feet, const Vector3 &p_facing, double p_delta) {
	const Transform3D current = p_body->get_global_transform();
	const Vector3 scale = current.basis.get_scale();
	Basis basis = current.basis;
	const Vector3 f = flat(p_facing);
	if (align_to_wall && f.length() > 1e-3f) {
		const float w = smooth(float(hold_time / 0.25));
		const Quaternion q = start_xf.basis.get_rotation_quaternion().slerp(Basis::looking_at(f.normalized(), UP).get_rotation_quaternion(), w);
		basis = Basis(q).scaled_local(scale);
	}
	const Transform3D xf = _body_at(p_feet, basis);
	const Vector3 previous = current.origin;
	p_body->set_global_transform(xf);
	if (CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(p_body)) {
		cb->set_velocity(p_delta > 0.0 ? (xf.origin - previous) / p_delta : Vector3());
	}
}

// Hanging: the hands hang_reach over the feet at the edge, the capsule radius + 0.08 m off the wall's face.
Vector3 FellowTraversal3D::_hang_feet_at(const Vector3 &p_edge, const Vector3 &p_inward) const {
	return p_edge - p_inward * (radius + 0.08f) - UP * hang_reach;
}

// Milestone 151 (decision 0282): a hanging foot's place (p_side 0: the left), braced (hang_brace_height): on the wall's
// face found in front of the body at p_y, the foot's height (under a ledge that stands out, the wall is further in than
// the edge); p_fallback where no wall is found within reach (an opening, a gap), or not braced.
Vector3 FellowTraversal3D::_hang_foot(int p_side, const Vector3 &p_feet, const Vector3 &p_inward, float p_y, const Vector3 &p_fallback, Vector3 *r_wall, float *r_found) const {
	if (r_found) {
		*r_found = 0.0f;
	}
	CollisionObject3D *body = _get_body();
	if (hang_brace_height <= 0.0f || !body || body->get_world_3d().is_null()) {
		return p_fallback;
	}
	const Vector3 left = UP.cross(p_inward).normalized();
	PhysicsDirectSpaceState3D *space = body->get_world_3d()->get_direct_space_state();
	HashSet<RID> exclude;
	exclude.insert(body->get_rid());
	PhysicsDirectSpaceState3D::RayParameters q;
	q.from = Vector3(p_feet.x, p_y, p_feet.z) + left * (p_side == 0 ? 0.13f : -0.13f);
	q.to = q.from + p_inward * (radius + 0.55f);
	q.exclude = exclude;
	q.collision_mask = collision_mask;
	PhysicsDirectSpaceState3D::RayResult r;
	if (!space->intersect_ray(q, r) || flat(r.normal).length() < 0.6f) {
		return p_fallback;
	}
	// Milestone 195 (decision 0337): the shin rises out from the foot — where the stone stands out above it (a string
	// course, a sill: CasaCrema's band 14 cm proud of its front, 20 cm over a braced foot), the foot is braced as far out
	// as that, under it, not in under it with the shin through it.
	Vector3 at = r.position;
	for (int k = 1; k <= 2; k++) {
		PhysicsDirectSpaceState3D::RayParameters qk = q;
		qk.from += UP * (0.13f * k);
		qk.to += UP * (0.13f * k);
		PhysicsDirectSpaceState3D::RayResult rk;
		if (space->intersect_ray(qk, rk) && flat(rk.normal).length() >= 0.6f && (rk.position - at).dot(p_inward) < 0.0f) {
			at -= p_inward * (at - rk.position).dot(p_inward);
		}
	}
	if (r_wall) {
		*r_wall = at;
	}
	if (r_found) {
		*r_found = 1.0f;
	}
	return at - p_inward * HANG_FOOT_OUT; // the ankle: the ball of the foot on the stone
}

// Milestone 198 (decision 0340): the stone just under a hold's edge (p_edge: on the face at the top's height) — how far
// out of the edge it stands within 12 cm under it (x, m; 0: none, or the face going back) and how far under the top its
// own top is (y): a moulding under a sill, a band under a cornice, a step. The hand wrapped over the edge clears it.
Vector2 FellowTraversal3D::_probe_lip(const Vector3 &p_edge, const Vector3 &p_inward) const {
	CollisionObject3D *body = _get_body();
	if (!body || !body->is_inside_tree() || p_inward == Vector3()) {
		return Vector2();
	}
	PhysicsDirectSpaceState3D *space = body->get_world_3d()->get_direct_space_state();
	HashSet<RID> exclude;
	exclude.insert(body->get_rid());
	Vector2 lip;
	for (int k = 1; k <= 4; k++) {
		PhysicsDirectSpaceState3D::RayParameters q;
		q.from = p_edge - UP * (0.03f * k) - p_inward * 0.3f;
		q.to = p_edge - UP * (0.03f * k) + p_inward * 0.05f;
		q.exclude = exclude;
		q.collision_mask = collision_mask;
		PhysicsDirectSpaceState3D::RayResult r;
		if (space->intersect_ray(q, r) && flat(r.normal).length() >= 0.5f) {
			const float out = (p_edge - r.position).dot(p_inward);
			if (out > lip.x && out < 0.2f) {
				if (lip.x < 0.015f && out >= 0.015f) {
					lip.y = 0.03f * k;
				}
				lip.x = out;
			}
		}
	}
	if (lip.x < 0.015f) {
		return Vector2();
	}
	// Its top: straight down onto it just inside its outer face.
	PhysicsDirectSpaceState3D::RayParameters q;
	q.from = p_edge - p_inward * (lip.x - 0.01f) + UP * 0.05f;
	q.to = q.from - UP * 0.2f;
	q.exclude = exclude;
	q.collision_mask = collision_mask;
	PhysicsDirectSpaceState3D::RayResult r;
	if (space->intersect_ray(q, r) && r.normal.y > 0.5f) {
		lip.y = MAX(0.0f, p_edge.y - r.position.y);
	} else {
		lip.y = MAX(0.0f, lip.y - 0.015f);
	}
	return lip;
}

// The ledge p_along metres along the edge (positive: the body's left, facing the wall): the wall's face just under the
// top found there, the top over it. False where the ledge ends: a corner, a gap, a step of more than 0.3 m, a face
// turned more than 50 degrees, a slope.
bool FellowTraversal3D::_probe_edge(const Vector3 &p_edge, const Vector3 &p_inward, float p_along, Ledge &r_ledge) const {
	CollisionObject3D *body = _get_body();
	if (!body || body->get_world_3d().is_null()) {
		return false;
	}
	PhysicsDirectSpaceState3D *space = body->get_world_3d()->get_direct_space_state();
	HashSet<RID> exclude;
	exclude.insert(body->get_rid());
	const Vector3 left = UP.cross(p_inward).normalized();
	const Vector3 p = p_edge + left * p_along;
	PhysicsDirectSpaceState3D::RayParameters fq;
	fq.from = p - p_inward * (radius + 0.3f) - UP * 0.08f;
	fq.to = p + p_inward * 0.3f - UP * 0.08f;
	fq.exclude = exclude;
	fq.collision_mask = collision_mask;
	PhysicsDirectSpaceState3D::RayResult fr;
	if (!space->intersect_ray(fq, fr)) {
		return false;
	}
	const Vector3 wn = flat(fr.normal);
	if (wn.length() < 0.6f) {
		return false;
	}
	const Vector3 inward = -wn.normalized();
	if (inward.dot(p_inward) < Math::cos(Math::deg_to_rad(50.0f))) {
		return false;
	}
	const Vector3 column = fr.position + inward * MAX(0.1f, radius * 0.3f);
	PhysicsDirectSpaceState3D::RayParameters tq;
	tq.from = Vector3(column.x, p_edge.y + 0.3f, column.z);
	tq.to = Vector3(column.x, p_edge.y - 0.3f, column.z);
	tq.exclude = exclude;
	tq.collision_mask = collision_mask;
	tq.hit_from_inside = true;
	PhysicsDirectSpaceState3D::RayResult tr;
	bool top = space->intersect_ray(tq, tr);
	if (top && tr.normal == Vector3() && hang_reach_up > 0.0f && fr.position.y + 0.2f < tq.from.y) {
		// Milestone 152 (decision 0288): climbing from hold to hold, the ray down began inside a hold over this one (a
		// string course just over a pediment's base): looked for again from just over the face found.
		tq.from.y = fr.position.y + 0.2f;
		top = space->intersect_ray(tq, tr);
	}
	if (!top || tr.normal == Vector3() || tr.normal.y < Math::cos(Math::deg_to_rad(max_ledge_slope))) {
		return false;
	}
	r_ledge = ledge;
	r_ledge.kind = KIND_HANG;
	r_ledge.out = 0.0f;
	r_ledge.spread = 0.24f;
	r_ledge.edge = Vector3(fr.position.x, tr.position.y, fr.position.z);
	r_ledge.inward = inward;
	r_ledge.top_normal = tr.normal;
	r_ledge.collider = tr.collider_id;
	return true;
}

// Milestone 81 (decision 0189): how far the edge goes on from where the body hangs (towards p_sign: + its left),
// found in 5 cm steps up to a metre.
float FellowTraversal3D::_edge_end(float p_sign) const {
	float last = 0.0f;
	Ledge l;
	for (float a = 0.05f; a <= 1.0f; a += 0.05f) {
		if (!_probe_edge(ledge.edge, ledge.inward, p_sign * a, l)) {
			break;
		}
		last = a;
	}
	return last;
}

// Milestone 152 (decision 0286): both hands on r_ledge — 0.24 m either side of where it was found (spread 0.24), or,
// with hold_min_width, a narrower hold (down to hold_min_width wide; its ends looked for in 2 cm steps up to 0.3 m
// each way) hung from its middle, each hand 5 cm in from an end. False where the hands do not fit.
bool FellowTraversal3D::_fit_hold(Ledge &r_ledge) const {
	// Milestone 152 (decision 0288): climbing from hold to hold, no hold where the hands have no room (a wall's top a
	// slot under a roof, a cornice under the soffit).
	if (hang_reach_up > 0.0f && !_hands_room(r_ledge, 0.12f)) {
		return false;
	}
	Ledge probe;
	if (_probe_edge(r_ledge.edge, r_ledge.inward, 0.24f, probe) && _probe_edge(r_ledge.edge, r_ledge.inward, -0.24f, probe)) {
		r_ledge.spread = 0.24f;
		return true;
	}
	if (hold_min_width <= 0.0f) {
		return false;
	}
	float ends[2] = { 0.0f, 0.0f }; // to its left end, to its right end
	for (int k = 0; k < 2; k++) {
		for (float a = 0.02f; a <= 0.301f; a += 0.02f) {
			if (!_probe_edge(r_ledge.edge, r_ledge.inward, k == 0 ? a : -a, probe)) {
				break;
			}
			ends[k] = a;
		}
	}
	const float width = ends[0] + ends[1] + 0.02f;
	if (width < hold_min_width - 1e-3f) {
		return false;
	}
	Ledge middle;
	if (!_probe_edge(r_ledge.edge, r_ledge.inward, (ends[0] - ends[1]) * 0.5f, middle)) {
		return false;
	}
	r_ledge.edge = middle.edge;
	r_ledge.inward = middle.inward;
	r_ledge.top_normal = middle.top_normal;
	r_ledge.collider = middle.collider;
	r_ledge.spread = CLAMP(width * 0.5f - 0.05f, 0.04f, 0.24f);
	return true;
}

// Milestone 152 (decision 0287): climbing from hold to hold (hang_reach_up), a hold with no room for the body over it —
// under an eave, a balcony — is still held where the hands have room on it (nothing p_height over its edge).
bool FellowTraversal3D::_hands_room(const Ledge &p_ledge, float p_height) const {
	CollisionObject3D *body = _get_body();
	if (hang_reach_up <= 0.0f || !body || body->get_world_3d().is_null()) {
		return false;
	}
	PhysicsDirectSpaceState3D *space = body->get_world_3d()->get_direct_space_state();
	HashSet<RID> exclude;
	exclude.insert(body->get_rid());
	PhysicsDirectSpaceState3D::RayParameters q;
	q.from = p_ledge.edge + p_ledge.inward * HOLD_IN + UP * HOLD_UP;
	q.to = q.from + UP * p_height;
	q.exclude = exclude;
	q.collision_mask = collision_mask;
	PhysicsDirectSpaceState3D::RayResult r;
	return !space->intersect_ray(q, r);
}

// Milestone 152 (decision 0285): room for a reach to r_to from p_from_feet — for the body hanging from it (out from it
// by 0.08 m steps to 0.32 m where a hold below it is in the way, as for a reach up; r_to.out set) and halfway, where the
// curve's control is put (p_bias added).
bool FellowTraversal3D::_fit_reach(Ledge &r_to, const Vector3 &p_from_feet, const Vector3 &p_bias, const HashSet<RID> &p_exclude, Vector3 &r_control) const {
	for (float o = 0.0f; o <= 0.33f; o += 0.08f) {
		const Vector3 to_feet = _hang_feet_at(r_to.edge, r_to.inward) - r_to.inward * o;
		const Vector3 control = (p_from_feet + to_feet) * 0.5f + p_bias;
		if (_capsule_free(to_feet + UP * 0.02f, radius * 0.95f, height - 0.04f, p_exclude) && _capsule_free(control + UP * 0.02f, radius * 0.95f, height - 0.04f, p_exclude)) {
			r_to.out = o;
			r_control = control;
			return true;
		}
	}
	r_to.out = 0.0f;
	return false;
}

// Where the ledge ends towards p_sign, the ledge round the corner: a wall meeting it (found looking on along the edge
// from where the body hangs) or the wall turning away (its side found from beyond the edge's end, a little behind the
// face, looking back); hung from at the same height, both hands on it, with room for the body there.
bool FellowTraversal3D::_find_corner(float p_sign, Ledge &r_ledge, Vector3 &r_control, int &r_how) const {
	CollisionObject3D *body = _get_body();
	if (!body || body->get_world_3d().is_null()) {
		return false;
	}
	PhysicsDirectSpaceState3D *space = body->get_world_3d()->get_direct_space_state();
	HashSet<RID> exclude;
	exclude.insert(body->get_rid());
	const Vector3 inward = ledge.inward;
	const Vector3 dir = UP.cross(inward).normalized() * p_sign;
	const Vector3 from_feet = _hang_feet_at(ledge.edge, inward);
	auto usable = [&](const Ledge &p_l) {
		Ledge hand;
		return Math::abs(p_l.edge.y - ledge.edge.y) < 0.3f && _probe_edge(p_l.edge, p_l.inward, 0.24f, hand) && _probe_edge(p_l.edge, p_l.inward, -0.24f, hand) && _capsule_free(_hang_feet_at(p_l.edge, p_l.inward) + UP * 0.02f, radius * 0.95f, height - 0.04f, exclude);
	};
	// A wall meeting it: its face across the way on.
	{
		PhysicsDirectSpaceState3D::RayParameters rq;
		rq.from = ledge.edge - inward * 0.12f - UP * 0.08f;
		rq.to = rq.from + dir * (radius + 0.7f);
		rq.exclude = exclude;
		rq.collision_mask = collision_mask;
		PhysicsDirectSpaceState3D::RayResult rr;
		if (space->intersect_ray(rq, rr)) {
			const Vector3 n = flat(rr.normal);
			if (n.length() > 0.6f && n.normalized().dot(-dir) > 0.8f) {
				Vector3 at = rr.position - inward * (radius + 0.25f);
				at.y = ledge.edge.y;
				Ledge l;
				if (_probe_edge(at, dir, 0.0f, l) && usable(l)) {
					r_ledge = l;
					r_control = (from_feet + _hang_feet_at(l.edge, l.inward)) * 0.5f;
					r_how = TRANSFER_INNER_CORNER;
					return true;
				}
			}
		}
	}
	// The wall turning away: its side, 0.32 m behind the face (the near hand 8 cm from the corner).
	const Vector3 c = ledge.edge + dir * _edge_end(p_sign);
	PhysicsDirectSpaceState3D::RayParameters rq;
	rq.from = c + dir * (radius + 0.45f) + inward * 0.32f - UP * 0.08f;
	rq.to = rq.from - dir * (radius + 0.9f);
	rq.exclude = exclude;
	rq.collision_mask = collision_mask;
	PhysicsDirectSpaceState3D::RayResult rr;
	if (space->intersect_ray(rq, rr)) {
		const Vector3 n = flat(rr.normal);
		Ledge l;
		if (n.length() > 0.6f && n.normalized().dot(dir) > 0.8f && _probe_edge(Vector3(rr.position.x, ledge.edge.y, rr.position.z), -dir, 0.0f, l) && usable(l)) {
			// Round the corner, wide of it.
			const float d = (radius + 0.08f) * 1.3f;
			r_ledge = l;
			r_control = c - inward * d + dir * d - UP * hang_reach;
			r_how = TRANSFER_OUTER_CORNER;
			return true;
		}
	}
	return false;
}

// A ledge to jump to from the hang, the way the controller wishes: along the edge past its end (the first edge within
// hang_jump_distance, at about the same height, hung from 0.3 m into it), up (within hang_jump_height, both hands on
// it) or (milestone 86) down (within hang_jump_depth, both hands on it); room for the body there and on the way.
bool FellowTraversal3D::_find_jump(const Vector3 &p_wish, Ledge &r_ledge, Vector3 &r_control, int &r_how) const {
	CollisionObject3D *body = _get_body();
	if (!body) {
		return false;
	}
	HashSet<RID> exclude;
	exclude.insert(body->get_rid());
	const Vector3 left = UP.cross(ledge.inward).normalized();
	const float along = p_wish.dot(left);
	const float up = MAX(p_wish.y, flat(p_wish).dot(ledge.inward));
	const Vector3 from_feet = _hang_feet_of(ledge);
	auto room = [&](const Vector3 &p_feet) {
		return _capsule_free(p_feet + UP * 0.02f, radius * 0.95f, height - 0.04f, exclude);
	};
	Ledge l;
	Ledge hold;
	const float away = -flat(p_wish).dot(ledge.inward);
	if (away > 0.5f && Math::abs(along) <= 0.35f && Math::abs(p_wish.y) <= 0.35f) {
		// Milestone 95 (decision 0203): back, to a ledge on the wall behind (within hang_jump_distance of the body's
		// back, at about this edge's height, facing this wall), turning round in the air.
		CollisionObject3D *body = _get_body();
		if (!body || body->get_world_3d().is_null()) {
			return false;
		}
		PhysicsDirectSpaceState3D *space = body->get_world_3d()->get_direct_space_state();
		HashSet<RID> exclude;
		exclude.insert(body->get_rid());
		PhysicsDirectSpaceState3D::RayParameters bq;
		bq.from = ledge.edge - ledge.inward * (radius + 0.08f) - UP * 0.08f;
		bq.to = bq.from - ledge.inward * (hang_jump_distance + radius + 0.6f);
		bq.exclude = exclude;
		bq.collision_mask = collision_mask;
		PhysicsDirectSpaceState3D::RayResult br;
		if (!space->intersect_ray(bq, br) || flat(br.normal).length() < 0.6f || flat(br.normal).normalized().dot(ledge.inward) < 0.8f) {
			return false;
		}
		if (!_probe_edge(Vector3(br.position.x, ledge.edge.y, br.position.z), -ledge.inward, 0.0f, l) || Math::abs(l.edge.y - ledge.edge.y) > 0.3f) {
			return false;
		}
		if (!_fit_hold(l)) {
			return false;
		}
		const Vector3 to_feet = _hang_feet_at(l.edge, l.inward);
		const Vector3 control = (from_feet + to_feet) * 0.5f + UP * 0.35f;
		if (room(to_feet) && room(control - UP * 0.05f)) {
			r_ledge = l;
			r_control = control;
			r_how = TRANSFER_JUMP_BACK;
			return true;
		}
		return false;
	}
	if (Math::abs(along) > 0.35f && Math::abs(p_wish.y) > 0.35f) {
		// Milestone 93 (decision 0201): along and up or down at once — the nearest edge past this one's end (within
		// hang_jump_distance), higher or lower by 0.4 m to hang_jump_height or hang_jump_depth, hung from 0.3 m into it.
		const float s = SIGN(along);
		const float v = SIGN(p_wish.y);
		// (Up to hang_reach_up for a reach, when it is higher than a jump goes.)
		const float reach = v > 0.0f ? (hang_reach_side > 0.0f && hang_reach_up > hang_jump_height ? hang_reach_up + 1e-3f : hang_jump_height) : hang_jump_depth;
		const float end = _edge_end(s);
		const float a0 = end + 0.3f;
		for (float a = a0; a <= a0 + hang_jump_distance; a += 0.1f) {
			for (float h = 0.4f; h <= reach; h += 0.1f) {
				if (!_probe_edge(ledge.edge + UP * (v * h), ledge.inward, s * a, hold)) {
					continue;
				}
				const float dy = hold.edge.y - ledge.edge.y;
				if (dy * v < 0.4f) {
					continue;
				}
				const Vector3 level = ledge.edge + UP * dy;
				const Ledge first = hold;
				if (!_probe_edge(level, ledge.inward, s * (a + 0.3f), l) || !_probe_edge(level, ledge.inward, s * (a + 0.55f), hold) || Math::abs(l.edge.y - ledge.edge.y - dy) > 0.3f) {
					// Milestone 152 (decision 0286): a narrow hold there, hung from its middle.
					l = first;
					if (hold_min_width <= 0.0f || !_fit_hold(l)) {
						break;
					}
				}
				// Milestone 152 (decision 0285): up and to the side within reach (hang_reach_up, hang_reach_side), hand over hand.
				if (v > 0.0f && hang_reach_side > 0.0f && hang_reach_up > 0.0f && dy <= hang_reach_up + 0.05f && a - end - 0.05f <= hang_reach_side + 1e-3f && _fit_reach(l, from_feet, -ledge.inward * 0.05f, exclude, r_control)) {
					r_ledge = l;
					r_how = TRANSFER_REACH_SIDE;
					return true;
				}
				if (v > 0.0f && h > hang_jump_height + 1e-3f) {
					break; // higher than a jump goes: only reached
				}
				const Vector3 to_feet = _hang_feet_at(l.edge, l.inward);
				const Vector3 control = (from_feet + to_feet) * 0.5f + UP * 0.35f;
				if (room(to_feet) && room(control - UP * 0.05f)) {
					r_ledge = l;
					r_control = control;
					r_how = TRANSFER_JUMP_DIAGONAL;
					return true;
				}
				break;
			}
		}
	} else if (Math::abs(along) > 0.5f) {
		const float s = SIGN(along);
		// The first edge found past the gap; hung from 0.3 m into it (the near hand 6 cm in).
		const float end = _edge_end(s);
		const float a0 = end + 0.3f;
		for (float a = a0; a <= a0 + hang_jump_distance; a += 0.1f) {
			Ledge first;
			if (!_probe_edge(ledge.edge, ledge.inward, s * a, first)) {
				continue;
			}
			if (!_probe_edge(ledge.edge, ledge.inward, s * (a + 0.3f), l) || !_probe_edge(ledge.edge, ledge.inward, s * (a + 0.55f), hold)) {
				// Milestone 152 (decision 0286): a narrow hold there, hung from its middle.
				l = first;
				if (hold_min_width <= 0.0f || !_fit_hold(l)) {
					break;
				}
			}
			// Milestone 152 (decision 0285): a gap within hang_reach_side, the other ledge at about this one's height, is
			// crossed hand over hand, the body swinging under the hands (out from the ledge where a hold below it is in the way).
			if (hang_reach_side > 0.0f && a - end - 0.05f <= hang_reach_side + 1e-3f && Math::abs(l.edge.y - ledge.edge.y) <= 0.35f && _fit_reach(l, from_feet, -UP * 0.06f, exclude, r_control)) {
				r_ledge = l;
				r_how = TRANSFER_REACH_SIDE;
				return true;
			}
			const Vector3 to_feet = _hang_feet_at(l.edge, l.inward);
			if (Math::abs(l.edge.y - ledge.edge.y) < 0.5f && room(to_feet) && room((from_feet + to_feet) * 0.5f + UP * 0.3f)) {
				r_ledge = l;
				r_control = (from_feet + to_feet) * 0.5f + UP * 0.35f;
				r_how = TRANSFER_JUMP_ALONG;
				return true;
			}
			break;
		}
		// Milestone 149 (decision 0279): nothing along the edge — round the corner past its end, to a ledge on the side of
		// the wall where it turns away (or standing out of it), 0.3 m to hang_jump_distance back from the corner, at about
		// this edge's height, both hands on it; the body out round the corner in the air, turning a quarter.
		const float e_end = _edge_end(s);
		const Vector3 corner = ledge.edge + left * (s * e_end);
		const Vector3 side_in = -left * s;
		for (float b = 0.3f; b <= hang_jump_distance + 1e-3f; b += 0.1f) {
			if (!_probe_edge(corner + ledge.inward * b, side_in, 0.0f, l) || Math::abs(l.edge.y - ledge.edge.y) > 0.5f) {
				continue;
			}
			if (!_probe_edge(l.edge, l.inward, 0.24f, hold) || !_probe_edge(l.edge, l.inward, -0.24f, hold)) {
				continue;
			}
			const Vector3 to_feet = _hang_feet_at(l.edge, l.inward);
			const Vector3 control = Vector3(corner.x, from_feet.y, corner.z) + left * (s * (radius + 0.35f)) - ledge.inward * (radius + 0.25f) + UP * 0.25f;
			if (room(to_feet) && room(control) && room((control + to_feet) * 0.5f)) {
				r_ledge = l;
				r_control = control;
				r_how = TRANSFER_JUMP_CORNER;
				return true;
			}
		}
	} else if (p_wish.y < -0.5f) {
		// Milestone 86: down to a ledge below (let go of this one, caught there).
		for (float h = 0.6f; h <= hang_jump_depth; h += 0.1f) {
			if (!_probe_edge(ledge.edge - UP * h, ledge.inward, 0.0f, l) || l.edge.y > ledge.edge.y - 0.4f) {
				continue;
			}
			if (!_fit_hold(l)) {
				continue;
			}
			// Out to the lower ledge's face (and 0.15 m more) first, then down: clear of a ledge that stands out.
			const Vector3 to_feet = _hang_feet_at(l.edge, l.inward);
			const Vector3 control = Vector3(to_feet.x, from_feet.y, to_feet.z) - ledge.inward * 0.15f;
			if (room(to_feet) && room(control) && room(from_feet * 0.25f + control * 0.5f + to_feet * 0.25f)) {
				r_ledge = l;
				r_control = control;
				r_how = TRANSFER_JUMP_DOWN;
				return true;
			}
		}
	} else if (up > 0.5f) {
		// Milestone 151 (decision 0282): a ledge within hang_reach_up is climbed to hand over hand, the body close to the
		// wall; one further (to hang_jump_height) is jumped to.
		// Milestone 203 (decision 0345): a leap no higher than leap_push_force carries the body; a hold beyond it, up to
		// hang_step_up_height, is stood up to from this one.
		const float leap_top = MIN(hang_jump_height, _leap_reach_max());
		const float top = MAX(MAX(leap_top, hang_reach_up), hang_step_up_height);
		Vector3 stand_feet;
		const bool can_stand = hang_step_up_height > 0.0f && _step_stand(ledge, stand_feet);
		// (From hold to hold, from 0.45 m: a hold 0.4-0.5 m over this one, its face under the probe at 0.6 m, is found.)
		for (float h = hang_reach_up > 0.0f ? 0.45f : 0.6f; h <= top + 1e-3f; h += 0.1f) {
			bool found = _probe_edge(ledge.edge + UP * h, ledge.inward, 0.0f, l);
			// Milestone 152 (decision 0286): a narrow hold above may be beside the middle of the hands.
			for (int k = 0; !found && hold_min_width > 0.0f && k < 2; k++) {
				found = _probe_edge(ledge.edge + UP * h, ledge.inward, k == 0 ? 0.16f : -0.16f, l);
			}
			if (!found || l.edge.y < ledge.edge.y + 0.4f) {
				continue;
			}
			if (!_fit_hold(l)) {
				continue;
			}
			const float dy = l.edge.y - ledge.edge.y;
			const bool reach = hang_reach_up > 0.0f && dy <= hang_reach_up + 0.05f;
			const bool leap_ok = dy <= leap_top + 0.05f;
			const bool step = !reach && !leap_ok && can_stand && dy <= hang_step_up_height + 0.05f;
			if (!reach && !leap_ok && !step) {
				continue;
			}
			Vector3 to_feet = _hang_feet_at(l.edge, l.inward);
			Vector3 control = (from_feet + to_feet) * 0.5f - ledge.inward * (reach ? 0.05f : 0.15f);
			bool fits = room(to_feet) && room(control);
			// Milestone 151: climbing from hold to hold, the body hangs further out from a ledge where one below it (the
			// one it leaves) stands out more, up to 0.32 m.
			for (float o = 0.08f; !fits && hang_reach_up > 0.0f && o <= 0.33f; o += 0.08f) {
				to_feet = _hang_feet_at(l.edge, l.inward) - l.inward * o;
				control = (from_feet + to_feet) * 0.5f - ledge.inward * (reach ? 0.05f : 0.15f);
				fits = room(to_feet) && room(control);
				l.out = fits ? o : 0.0f;
			}
			if (fits) {
				r_ledge = l;
				r_control = control;
				r_how = reach ? TRANSFER_REACH_UP : (leap_ok ? TRANSFER_JUMP_UP : TRANSFER_STEP_UP);
				return true;
			}
		}
		// Milestone 152 (decision 0288): an eave's lip over the hold and out from it (0.3 m at least), within reach: the
		// body hangs out from the wall under the eave.
		if (hang_reach_up > 0.0f) {
			for (float h = 0.1f; h <= hang_reach_up + 1e-3f; h += 0.05f) {
				bool found = false;
				for (int k = 0; !found && k < 2; k++) {
					found = _probe_edge(ledge.edge + UP * h - ledge.inward * (0.4f * float(k)), ledge.inward, 0.0f, l) && (ledge.edge - l.edge).dot(ledge.inward) >= 0.3f && l.edge.y >= ledge.edge.y + 0.1f;
				}
				if (!found) {
					continue;
				}
				if (l.edge.y - ledge.edge.y > hang_reach_up + 0.05f || !_fit_hold(l)) {
					break;
				}
				if (_fit_reach(l, from_feet, -ledge.inward * 0.05f, exclude, r_control)) {
					r_ledge = l;
					// Milestone 205 (decision 0347): with leap_push_force (an arcade hero's), leapt to — up and out from
					// the wall to the lip, the legs swinging free under it: reached for, the body had drifted out from the
					// wall to it with nothing pushing it, the legs hanging.
					r_how = leap_push_force > 0.0f ? TRANSFER_JUMP_UP : TRANSFER_REACH_UP;
					return true;
				}
				break;
			}
		}
		// Milestone 152 (decision 0288): nothing over the hands — a hold above and beside them, within reach (hang_reach_up
		// up, 0.3-0.9 m along the edge, the nearest first, the wish's side first), is reached up and across.
		if (hang_reach_up > 0.0f && hang_reach_side > 0.0f) {
			const float first = along < 0.0f ? -1.0f : 1.0f;
			for (int k = 0; k < 6; k++) {
				const float a = (0.3f + 0.3f * float(k / 2)) * (k % 2 == 0 ? first : -first);
				for (float h = 0.6f; h <= hang_reach_up + 1e-3f; h += 0.1f) {
					if (!_probe_edge(ledge.edge + UP * h, ledge.inward, a, l) || l.edge.y < ledge.edge.y + 0.4f) {
						continue;
					}
					if (l.edge.y - ledge.edge.y > hang_reach_up + 0.05f || !_fit_hold(l)) {
						break;
					}
					if (_fit_reach(l, from_feet, -ledge.inward * 0.05f, exclude, r_control)) {
						r_ledge = l;
						r_how = TRANSFER_REACH_SIDE;
						return true;
					}
					break;
				}
			}
		}
	}
	return false;
}

// Milestone 84 (decision 0192): the edge of the floor the body walks over (p_direction, flat): no floor a step ahead
// within drop_min (1 m) below, the floor's side found looking back from there; hung from facing back into it, both
// hands on it, room for the body hanging and just over the edge outside it (r_mid: where it goes before it goes down).
bool FellowTraversal3D::_find_drop(const Vector3 &p_direction, Ledge &r_ledge, Vector3 &r_mid) const {
	CollisionObject3D *body = _get_body();
	if (!body || body->get_world_3d().is_null()) {
		return false;
	}
	const Vector3 dir = flat(p_direction);
	if (dir.length() < 1e-3f) {
		return false;
	}
	const Vector3 d = dir.normalized();
	PhysicsDirectSpaceState3D *space = body->get_world_3d()->get_direct_space_state();
	HashSet<RID> exclude;
	exclude.insert(body->get_rid());
	const Vector3 feet = _feet_of(body->get_global_transform());
	const Vector3 ahead = feet + d * (radius + 0.2f);
	PhysicsDirectSpaceState3D::RayParameters dq;
	dq.from = ahead + UP * 0.3f;
	dq.to = ahead - UP * 1.0f;
	dq.exclude = exclude;
	dq.collision_mask = collision_mask;
	PhysicsDirectSpaceState3D::RayResult dr;
	if (space->intersect_ray(dq, dr)) {
		return false; // the floor goes on (or steps down less than a metre)
	}
	PhysicsDirectSpaceState3D::RayParameters bq;
	bq.from = ahead - UP * 0.12f;
	bq.to = bq.from - d * (radius + 0.45f);
	bq.exclude = exclude;
	bq.collision_mask = collision_mask;
	PhysicsDirectSpaceState3D::RayResult br;
	if (!space->intersect_ray(bq, br) || flat(br.normal).length() < 0.6f || flat(br.normal).normalized().dot(d) < 0.8f) {
		return false;
	}
	Ledge l;
	if (!_probe_edge(Vector3(br.position.x, feet.y, br.position.z), -d, 0.0f, l) || Math::abs(l.edge.y - feet.y) > 0.15f) {
		return false;
	}
	Ledge hand;
	if (!_probe_edge(l.edge, l.inward, 0.24f, hand) || !_probe_edge(l.edge, l.inward, -0.24f, hand)) {
		return false;
	}
	const Vector3 mid = Vector3(l.edge.x, feet.y + 0.02f, l.edge.z) - l.inward * (radius + 0.1f);
	if (!_capsule_free(_hang_feet_at(l.edge, l.inward) + UP * 0.02f, radius * 0.95f, height - 0.04f, exclude) || !_capsule_free(mid + UP * 0.02f, radius * 0.95f, height - 0.04f, exclude)) {
		return false;
	}
	r_ledge = l;
	r_mid = mid;
	return true;
}

// Into the hang over the edge: out over it, then down, turning to face the wall; the hands reaching for the edge.
bool FellowTraversal3D::_start_drop(const Ledge &p_ledge, const Vector3 &p_mid) {
	CollisionObject3D *body = _get_body();
	if (!body) {
		return false;
	}
	const Vector3 feet = _feet_of(body->get_global_transform());
	const Vector3 facing = -body->get_global_transform().basis.get_column(2);
	const Vector3 wish = flat(intent);
	if (!_start_hang(p_ledge, false)) {
		return false;
	}
	_start_transfer(ledge, p_mid, TRANSFER_DROP, drop_duration);
	transfer.from_feet = feet;
	transfer.from_inward = flat(facing).length() > 1e-3f ? flat(facing).normalized() : -ledge.inward;
	const Vector3 left = UP.cross(ledge.inward).normalized();
	transfer.from_hands[0] = ledge.edge + left * 0.24f + ledge.inward * HOLD_IN + UP * HOLD_UP;
	transfer.from_hands[1] = ledge.edge - left * 0.24f + ledge.inward * HOLD_IN + UP * HOLD_UP;
	// The wish that walked it over the edge points away from the wall: held as it was, it does nothing (it would let
	// go); changed, it is the world's again.
	remap = wish.length() > 0.3f;
	remap_from = remap ? wish.normalized() : Vector3();
	remap_to = Vector3();
	_step_transfer(0.0);
	return true;
}

bool FellowTraversal3D::try_drop(const Vector3 &p_direction) {
	CollisionObject3D *body = _get_body();
	if (!body || active || !hang) {
		return false;
	}
	_read_body_shape(body);
	Vector3 d = flat(p_direction);
	if (d.length() < 1e-3f) {
		d = flat(intent);
	}
	if (d.length() < 1e-3f) {
		d = flat(-body->get_global_transform().basis.get_column(2));
	}
	Ledge l;
	Vector3 mid;
	return _find_drop(d, l, mid) && _start_drop(l, mid);
}

void FellowTraversal3D::_start_transfer(const Ledge &p_to, const Vector3 &p_control, int p_how, double p_duration) {
	transfer.active = true;
	transfer.how = p_how;
	transfer.t = 0.0;
	transfer.duration = MAX(p_duration, 0.05);
	// Milestone 153 (decision 0290): a leap winds up first, the move made longer by as much.
	const bool leap = p_how == TRANSFER_JUMP_ALONG || p_how == TRANSFER_JUMP_UP || p_how == TRANSFER_JUMP_DOWN || p_how == TRANSFER_JUMP_DIAGONAL || p_how == TRANSFER_JUMP_BACK || p_how == TRANSFER_JUMP_CORNER;
	transfer.windup = leap ? double(hang_leap_windup) : 0.0;
	transfer.from_feet = hang_feet;
	transfer.control = p_control;
	transfer.to = p_to;
	transfer.to.kind = KIND_HANG;
	transfer.to_feet = _hang_feet_of(p_to);
	// Milestone 198 (decision 0340): a leap up, along or across timed as a clip's — its own time (a leap longer than the
	// clip's played slower, as a body's flight takes longer: by the square root of the ways' ratio, within 0.8-1.6 times
	// — a flight under gravity's pull; at 1.25 at most a 2 m leap up had the hips at 8 m/s), no wind-up of the
	// traversal's (the clip's push is the wind-up).
	transfer.timing = -1;
	const int timing = p_how == TRANSFER_JUMP_UP ? LEAP_UP : ((p_how == TRANSFER_JUMP_ALONG || p_how == TRANSFER_JUMP_DIAGONAL) ? LEAP_ALONG : -1);
	if (timing >= 0 && leap_timing[timing].time > 0.0f && leap_timing[timing].progress.size() >= 2) {
		const Vector3 d = transfer.to_feet - transfer.from_feet;
		const float way = timing == LEAP_UP ? MAX(0.05f, d.y) : MAX(0.05f, flat(d).length());
		transfer.timing = timing;
		transfer.duration = leap_timing[timing].time * CLAMP(Math::sqrt(way / leap_timing[timing].reach), 0.8f, 1.6f);
		transfer.windup = 0.0;
	}
	// Milestone 200 (decision 0342): a leap up in flight under leap_gravity — a dip, a push from rest to the speed that
	// carries the body to the dead point (the settle's drop over the hang's height: the clip's lift over its end at its
	// catch), the flight decelerating by gravity alone, the catch at the dead point and the settle into the hang (the
	// clip's own time); the clip's push, flight and settle played over them. Scaled from the clip's 0.7 m onto a 2.3 m
	// leap, the rise had gone at 7 m/s and stopped at 3.5 g, then crept on at 1 m/s for 0.4 s.
	transfer.ballistic = false;
	if (transfer.timing == LEAP_UP && leap_gravity > 0.0f) {
		const LeapTiming &l = leap_timing[LEAP_UP];
		const float f_rel = MAX(l.hands.x, l.hands.z);
		const float f_cat = MAX(MAX(l.hands.y, l.hands.w), f_rel + 0.05f);
		const float settle = CLAMP(_sample(l.progress, f_cat) * l.reach + _sample(l.lift, f_cat) - l.reach, 0.05f, 0.5f);
		const float clip_push = CLAMP(_sample(l.progress, f_rel) * l.reach + _sample(l.lift, f_rel), 0.1f, LEAP_PUSH_MAX);
		const float rise = MAX(0.05f, transfer.to_feet.y - transfer.from_feet.y);
		const float top = rise + settle;
		float push = MIN(CLAMP(LEAP_PUSH_SHARE * top, clip_push, LEAP_PUSH_MAX), LEAP_PUSH_MOST * top);
		float speed = Math::sqrt(2.0f * leap_gravity * MAX(0.05f, top - push));
		transfer.ballistic = true;
		transfer.b_dip = LEAP_DIP;
		transfer.b_push = push;
		transfer.b_dip_time = LEAP_DIP_TIME;
		if (leap_push_force > 0.0f) {
			// Milestone 203 (decision 0345): a person's push — the support force rising and falling as a half sine to
			// leap_push_force at its peak (the hips' acceleration (F - 1) g there), from rest: the push's time 2 push / v;
			// no dip down (hanging on straight arms the hips cannot sink: the body swings out from the wall instead).
			// Milestone 204 (decision 0346): the push long enough for that force to give the speed the dead point needs
			// (a push of d to a speed v peaks at 1 + pi v^2 / (4 d g)): shorter, the speed had been cut and the body caught
			// short of its hang, lifted 9 cm in a frame.
			push = MAX(push, MIN(LEAP_PUSH_MAX, top / (2.0f * (leap_push_force - 1.0f) / float(Math::PI) + 1.0f)));
			speed = Math::sqrt(2.0f * leap_gravity * MAX(0.05f, top - push));
			speed = MIN(speed, Math::sqrt(4.0f * push * (leap_push_force - 1.0f) * leap_gravity / float(Math::PI)));
			transfer.b_push = push;
			transfer.b_push_time = 2.0f * push / speed;
		} else {
			transfer.b_push_time = 2.0f * (push + LEAP_DIP) / speed;
		}
		transfer.b_speed = speed;
		transfer.b_settle = settle;
		transfer.b_flight_time = speed / leap_gravity;
		transfer.b_settle_time = MAX(0.25f, l.time * (1.0f - f_cat));
		transfer.duration = transfer.b_dip_time + transfer.b_push_time + transfer.b_flight_time + transfer.b_settle_time;
		transfer.b_clip_release = f_rel;
		transfer.b_clip_catch = f_cat;
		transfer.b_release = float((transfer.b_dip_time + transfer.b_push_time) / transfer.duration);
		transfer.b_catch = float((transfer.b_dip_time + transfer.b_push_time + transfer.b_flight_time) / transfer.duration);
	}
	// Milestone 203 (decision 0345): a reach between holds no faster than climb_pull_speed pulls the body up (its rise over
	// three quarters of the move, eased: at its fastest twice its mean).
	if (climb_pull_speed > 0.0f && (p_how == TRANSFER_REACH_UP || p_how == TRANSFER_REACH_SIDE)) {
		const float rise = MAX(0.0f, transfer.to_feet.y - transfer.from_feet.y);
		transfer.duration = MAX(transfer.duration, double(2.0f * rise / climb_pull_speed));
	}
	if (p_how == TRANSFER_STEP_UP) {
		// Milestone 203 (decision 0345): pulled up until the chest is at the edge, pressed up on the hands with a foot on the
		// top, stood up on it, reached up to the next hold (on the toes, if it needs), hung from it — each phase eased from
		// rest to rest, no faster than a person moves the body that way.
		const float a_y = ledge.edge.y;
		const float pull = climb_pull_speed > 0.0f ? climb_pull_speed : 1.0f;
		Vector3 stand;
		Vector3 face = ledge.edge + ledge.inward * STEP_MIN_DEPTH;
		if (!_step_stand(ledge, stand, &face)) {
			stand = ledge.edge - ledge.inward * (STEP_OFF - STEP_HIPS_BACK);
			stand.y = a_y;
		}
		transfer.stand_feet = stand;
		transfer.from_edge = ledge.edge;
		transfer.face = face;
		const float hips_over_feet = STEP_STAND;
		const float reach = MAX(0.0f, (p_to.edge.y + HOLD_UP - stand.y) - hang_reach);
		transfer.s_feet[0] = transfer.from_feet.y - a_y;
		transfer.s_feet[1] = STEP_PULL - hips_over_feet;
		transfer.s_feet[2] = STEP_PRESS - hips_over_feet;
		// (standing straight — on a narrow top the knees have nowhere to bend but into the stone; reaching, up on the toes as
		// far as the hold needs)
		transfer.s_feet[3] = stand.y - a_y;
		transfer.s_feet[4] = stand.y - a_y + MIN(0.35f, reach);
		transfer.s_feet[5] = transfer.to_feet.y - a_y;
		const float t[5] = {
			MAX(0.6f, 1.5f * (transfer.s_feet[1] - transfer.s_feet[0]) / pull),
			MAX(0.6f, 1.5f * (transfer.s_feet[2] - transfer.s_feet[1]) / STEP_PRESS_SPEED),
			MAX(0.6f, 1.5f * (transfer.s_feet[3] - transfer.s_feet[2]) / STEP_STAND_SPEED),
			STEP_REACH_TIME,
			MAX(STEP_HANG_TIME, 1.5f * Math::abs(transfer.s_feet[5] - transfer.s_feet[4]) / pull),
		};
		const float total = t[0] + t[1] + t[2] + t[3] + t[4];
		float acc = 0.0f;
		for (int i = 0; i < 5; i++) {
			acc += t[i];
			transfer.s_end[i] = acc / total;
		}
		transfer.duration = total;
		transfer.windup = 0.0;
		transfer.timing = -1;
		transfer.ballistic = false;
	}
	transfer.duration += transfer.windup;
	transfer.from_inward = ledge.inward;
	transfer.from_normal = ledge.top_normal.y > 0.3f ? ledge.top_normal : UP;
	{
		const Vector3 to_left = UP.cross(transfer.to.inward).normalized();
		for (int s = 0; s < 2; s++) {
			transfer.from_lip[s] = hints.hold_lip[s];
			const Vector3 at = transfer.to.edge + to_left * (s == 0 ? transfer.to.spread : -transfer.to.spread);
			transfer.to_lip[s] = _probe_lip(at, transfer.to.inward);
			lip_point[s] = at;
			lip_value[s] = transfer.to_lip[s];
		}
	}
	transfer.from_hands[0] = hints.hand[0];
	transfer.from_hands[1] = hints.hand[1];
	transfer.from_hold_hands[0] = hints.hand[0];
	transfer.from_hold_hands[1] = hints.hand[1];
	if (p_how == TRANSFER_REACH_UP || p_how == TRANSFER_STEP_UP) {
		// Milestone 151: the hands in turn, the one that followed last time leading.
		reach_lead = 1 - reach_lead;
		transfer.lead = reach_lead;
	} else {
		// A jump: the hand on the side it goes to (to the left: the left hand) leads.
		const Vector3 left = UP.cross(ledge.inward).normalized();
		transfer.lead = (p_to.edge - ledge.edge).dot(left) >= 0.0f ? 0 : 1;
	}
	if (p_how == TRANSFER_JUMP_ALONG || p_how == TRANSFER_JUMP_UP || p_how == TRANSFER_JUMP_DOWN || p_how == TRANSFER_JUMP_DIAGONAL || p_how == TRANSFER_JUMP_BACK || p_how == TRANSFER_JUMP_CORNER || p_how == TRANSFER_REACH_SIDE) {
		shimmy_velocity = 0.0f;
	}
	global_stats.transfers.increment();
	emit_signal(SNAME("hang_transfer_started"), _ledge_dict(transfer.to), p_how, transfer.duration, transfer.lead);
}

// The body on its way to the other ledge: its feet along the curve, its facing turning, the hands moving to the new
// edge (let go of in a jump, caught at its end).
void FellowTraversal3D::_step_transfer(double p_delta) {
	CollisionObject3D *body = _get_body();
	if (!body) {
		_end_hang(false);
		return;
	}
	if (transfer.how == TRANSFER_STEP_UP) {
		_step_up_step(p_delta);
		return;
	}
	transfer.t += p_delta / transfer.duration;
	const float u = float(MIN(transfer.t, 1.0));
	// Milestone 151: reaching up, the body is pulled up once the leading hand has the ledge.
	const bool reach_up = transfer.how == TRANSFER_REACH_UP;
	const bool reach_side = transfer.how == TRANSFER_REACH_SIDE; // milestone 152: the same, across
	float w = (reach_up || reach_side) ? smooth(CLAMP((u - 0.2f) / 0.75f, 0.0f, 1.0f)) : smooth(u);
	// Milestone 203 (decision 0345): with climb_pull_speed, reaching up the body is pulled up (on the lower hold, the feet
	// stepping up the wall) from the start and the hand reaches the hold as the body gets there — a hand that took it
	// first had yanked the body up to it.
	const bool pulled = reach_up && climb_pull_speed > 0.0f;
	const bool pulled_side = reach_side && climb_pull_speed > 0.0f;
	if (pulled || pulled_side) {
		w = smooth(CLAMP(u / 0.75f, 0.0f, 1.0f));
	}
	// Milestone 153 (decision 0290): a leap with a wind-up — the body still while it winds up, then from rest, faster
	// through the push off the wall and on to the ledge, caught with its speed (slowed by gravity going up, sped going
	// down); x: the flight's part.
	const bool styled = transfer.windup > 0.0;
	const float lead_in = styled ? float(transfer.windup / transfer.duration) : 0.0f;
	const float x = styled ? CLAMP((u - lead_in) / (1.0f - lead_in), 0.0f, 1.0f) : u;
	if (styled) {
		w = leap_curve(x, LEAP_PUSH, transfer.how == TRANSFER_JUMP_UP ? 0.55f : (transfer.how == TRANSFER_JUMP_DOWN ? 1.35f : 0.9f));
	}
	Vector3 feet = transfer.from_feet * ((1.0f - w) * (1.0f - w)) + transfer.control * (2.0f * (1.0f - w) * w) + transfer.to_feet * (w * w);
	// Milestone 198 (decision 0340): timed as a clip's — the body where its hips were along the move, lifted as they
	// were: up from the push, over the top, dropping into the catch.
	const LeapTiming *timed = transfer.timing >= 0 ? &leap_timing[transfer.timing] : nullptr;
	if (timed) {
		w = _sample(timed->progress, u);
		feet = transfer.from_feet.lerp(transfer.to_feet, w) + UP * _sample(timed->lift, u);
		if (transfer.ballistic) {
			// Milestone 200 (decision 0342): down a little, the push (a constant acceleration from rest), the flight under
			// gravity to the dead point, the settle into the hang; along and across, from the push's start to the dead point.
			const float t = u * float(transfer.duration);
			const float t_push = transfer.b_dip_time;
			const float t_fly = t_push + transfer.b_push_time;
			const float t_top = t_fly + transfer.b_flight_time;
			float y;
			float swing = 0.0f; // milestone 203: out from the wall (the dip of a body on straight arms)
			const bool human = leap_push_force > 0.0f;
			if (t < t_push) {
				y = human ? 0.0f : -transfer.b_dip * smooth(t / t_push);
				swing = human ? transfer.b_dip * smooth(t / t_push) : 0.0f;
			} else if (t < t_fly) {
				const float k = (t - t_push) / transfer.b_push_time;
				if (human) {
					// (the support force a half sine: the hips' speed 1 - cos, their rise k - sin(pi k) / pi)
					y = transfer.b_push * (k - Math::sin(k * float(Math::PI)) / float(Math::PI));
					swing = transfer.b_dip * (1.0f - smooth(MIN(1.0f, k * 1.5f)));
				} else {
					y = -transfer.b_dip + (transfer.b_push + transfer.b_dip) * k * k;
				}
			} else if (t < t_top) {
				const float k = t - t_fly;
				y = transfer.b_push + transfer.b_speed * k - 0.5f * leap_gravity * k * k;
			} else {
				y = (transfer.to_feet.y - transfer.from_feet.y) + transfer.b_settle * (1.0f - smooth(CLAMP((t - t_top) / transfer.b_settle_time, 0.0f, 1.0f)));
			}
			w = smooth(CLAMP((t - t_push) / (t_top - t_push), 0.0f, 1.0f));
			// Milestone 204 (decision 0346): from the push to the dead point the hips kept where they were off the body (the
			// clip's own crouch and rise taken out: the body's arc is the push's and gravity's — with them, it had floated at
			// 0.8 g), let go over the settle.
			if (human && t >= t_push) {
				hints.hips_hold_weight = t < t_top ? 1.0f : 1.0f - smooth(CLAMP((t - t_top) / transfer.b_settle_time, 0.0f, 1.0f));
			}
			const float fly = CLAMP((t - t_fly) / transfer.b_flight_time, 0.0f, 1.0f);
			feet = transfer.from_feet.lerp(transfer.to_feet, w) - flat(transfer.from_inward).normalized() * (LEAP_OUT * Math::sin(fly * float(Math::PI)) + swing);
			feet.y = transfer.from_feet.y + y;
		} else if (transfer.timing == LEAP_UP) {
			// Up: the hips' height the clip's scaled onto the leap's rise — the more in the middle of the way, the less at
			// its ends (the push's dip and the rise past the end as the clip's): scaled evenly, the rise had stopped at the
			// end's height from three times the clip's speed in a frame, at 20 g.
			const float z = _sample(timed->progress, u) * timed->reach + _sample(timed->lift, u);
			feet.y = transfer.from_feet.y + _leap_rise(z, timed->reach, transfer.to_feet.y - transfer.from_feet.y);
		}
	}
	if (transfer.how == TRANSFER_DROP) {
		// Out over the edge (the first 40 %), then straight down.
		feet = u < 0.4f ? transfer.from_feet.lerp(transfer.control, smooth(u / 0.4f)) : transfer.control.lerp(transfer.to_feet, smooth((u - 0.4f) / 0.6f));
	}
	const Vector3 a = flat(transfer.from_inward).normalized();
	const Vector3 b = flat(transfer.to.inward).normalized();
	const float angle = Math::atan2(a.cross(b).dot(UP), a.dot(b));
	const Vector3 inward = a.rotated(UP, angle * w);
	_place(body, feet, inward, p_delta);
	hang_feet = feet;
	const Vector3 left = UP.cross(inward).normalized();
	const Vector3 to_left = UP.cross(transfer.to.inward).normalized();
	const bool jump = transfer.how == TRANSFER_JUMP_ALONG || transfer.how == TRANSFER_JUMP_UP || transfer.how == TRANSFER_JUMP_DOWN || transfer.how == TRANSFER_JUMP_DIAGONAL || transfer.how == TRANSFER_JUMP_BACK || transfer.how == TRANSFER_JUMP_CORNER;
	hints.active = true;
	hints.kind = KIND_HANG;
	hints.slide = 0.0f;
	hints.inward = inward;
	hints.left = left;
	const Vector3 to_hands[2] = {
		transfer.to.edge + to_left * transfer.to.spread + transfer.to.inward * HOLD_IN + UP * HOLD_UP,
		transfer.to.edge - to_left * transfer.to.spread + transfer.to.inward * HOLD_IN + UP * HOLD_UP,
	};
	const float hold = jump ? 1.0f - 0.85f * Math::sin(u * float(Math::PI)) : (transfer.how == TRANSFER_DROP ? smooth(MIN(1.0f, u * 2.0f)) : 1.0f);
	const Vector3 to_normal = transfer.to.top_normal.y > 0.3f ? transfer.to.top_normal : UP;
	// Milestone 154 (decision 0293): the eyes on the next hold from the move's start (a leap's wind-up included).
	hints.look = (to_hands[0] + to_hands[1]) * 0.5f;
	hints.look_weight = 1.0f;
	const Vector3 face = feet + inward * (radius + 0.02f) + UP * (hang_brace_height > 0.0f ? hang_brace_height : 0.35f);
	for (int h = 0; h < 2; h++) {
		hints.hand[h] = transfer.from_hands[h].lerp(to_hands[h], w);
		hints.hand_weight[h] = hold;
		// Milestone 153 (decision 0291): the hands on a hold at a jump's ends and a drop's, all along a corner.
		hints.hand_grip[h] = (jump || transfer.how == TRANSFER_DROP) ? ((u < 0.08f || u > 0.92f) ? 1.0f : 0.0f) : 1.0f;
		hints.hand_reach[h] = (jump || transfer.how == TRANSFER_DROP) ? ((u < 0.08f || u > 0.92f) ? 1.0f : (u - 0.08f) / 0.84f) : 1.0f;
		hints.hold_normal[h] = w < 0.5f ? transfer.from_normal : to_normal;
		hints.hold_lip[h] = w < 0.5f ? transfer.from_lip[h] : transfer.to_lip[h];
		hints.hold[h] = w < 0.5f ? transfer.from_hands[h] : to_hands[h];
		// Milestone 195 (decision 0337): on the stone found there, as the hang's own (it had been the face's plane at the
		// capsule's side: the ankle on the wall, the ball of the foot and the toes in it).
		hints.foot[h] = _hang_foot(h, feet, inward, face.y, face + left * (h == 0 ? 0.14f : -0.14f), &hints.wall[h], &hints.wall_weight[h]);
		hints.foot_weight[h] = jump ? 0.3f : (transfer.how == TRANSFER_DROP ? 0.8f * smooth(MAX(0.0f, u - 0.4f) / 0.6f) : 0.8f);
		hints.foot_follow[h] = 1.0f;
	}
	Vector3 body_offset;
	if (timed) {
		// Milestone 198: the hands let go and catch when the clip's did (the leading hand, then the other), on arcs out
		// from the wall; the feet off the wall as the first hand lets go, on it again as the last catches.
		const float brace = hang_brace_height > 0.0f ? hang_brace_height : 0.35f;
		const Vector3 from_left = UP.cross(transfer.from_inward).normalized();
		const Vector3 from_face = transfer.from_feet + transfer.from_inward * (radius + 0.02f) + UP * brace;
		const Vector3 to_face = transfer.to_feet + transfer.to.inward * (radius + 0.02f) + UP * brace;
		Vector4 hs = timed->hands;
		if (transfer.ballistic) {
			// (milestone 200: the clip's let-go and catch where its push and flight are played)
			hs = Vector4(_leap_clip_to_move(hs.x), _leap_clip_to_move(hs.y), _leap_clip_to_move(hs.z), _leap_clip_to_move(hs.w));
		}
		const float off_wall = smooth(CLAMP((u - MIN(hs.x, hs.z)) / 0.12f, 0.0f, 1.0f));
		const float on_wall = smooth(CLAMP((u - MAX(hs.y, hs.w)) / 0.15f, 0.0f, 1.0f));
		// Milestone 206 (decision 0348): to a lip standing out over the hold left (an eave's), the hands round it — out past
		// its front at the hold's height, up, and onto its top from above and outside — the IK theirs from a third of the
		// way (the clip's arm reaching straight up had put them through the eave, then onto the lip in a frame).
		const Vector3 from_mid = (transfer.from_hands[0] + transfer.from_hands[1]) * 0.5f;
		const Vector3 to_mid = (to_hands[0] + to_hands[1]) * 0.5f;
		const bool round_lip = transfer.ballistic && flat(to_mid - from_mid).dot(-flat(transfer.from_inward).normalized()) >= LIP_ROUND_OUT;
		for (int h = 0; h < 2; h++) {
			const bool lead = h == transfer.lead;
			float rel = lead ? hs.x : hs.z;
			float cat = lead ? hs.y : hs.w;
			if (round_lip) {
				// (round the lip from the push's start to the dead point, eased: let go with the clip, a short leap's hands
				// had gone 0.55 m in a tenth of a second)
				rel = float(transfer.b_dip_time / transfer.duration) + (lead ? 0.0f : 0.04f);
				cat = transfer.b_catch;
			}
			float k = smooth(CLAMP((u - rel) / MAX(cat - rel, 0.02f), 0.0f, 1.0f));
			if (transfer.ballistic && !round_lip) {
				// Milestone 200 (decision 0342): up with the body as it flies (fast off the push, slowing to the dead point)
				// and a little ahead of it — eased in and out, the hands had stayed by the chest as the body flew past them.
				const float kt = CLAMP((u - rel) / MAX(cat - rel, 0.02f), 0.0f, 1.0f);
				k = kt >= 1.0f ? 1.0f : 1.0f - Math::pow(1.0f - kt, LEAP_HANDS_LEAD);
			}
			const float arc = Math::sin(k * float(Math::PI));
			hints.hand[h] = transfer.from_hands[h].lerp(to_hands[h], k) - inward * (0.15f * arc) + UP * (0.06f * arc);
			if (round_lip) {
				// (a cubic: out first at the hold's height — the eave's underside is just over it —, then up past the lip's
				// front, onto its top from above and outside)
				Vector3 c1 = to_hands[h] - transfer.to.inward * LIP_ROUND_CONTROL;
				c1.y = transfer.from_hands[h].y;
				const Vector3 c2 = to_hands[h] - transfer.to.inward * (0.45f * LIP_ROUND_CONTROL) + UP * 0.12f;
				const float m = 1.0f - k;
				hints.hand[h] = transfer.from_hands[h] * (m * m * m) + c1 * (3.0f * m * m * k) + c2 * (3.0f * m * k * k) + to_hands[h] * (k * k * k);
			}
			hints.hand_weight[h] = 1.0f;
			hints.hand_grip[h] = (k <= 0.0f || k >= 1.0f) ? 1.0f : 0.0f;
			hints.hand_reach[h] = k <= 0.0f ? 1.0f : (round_lip ? MIN(1.0f, 0.5f + 1.5f * k) : k);
			hints.hold_normal[h] = k < 0.5f ? transfer.from_normal : to_normal;
			hints.hold_lip[h] = k < 0.5f ? transfer.from_lip[h] : transfer.to_lip[h];
			hints.hold[h] = k < 0.5f ? transfer.from_hands[h] : to_hands[h];
			if (on_wall > 0.0f) {
				hints.foot[h] = _hang_foot(h, transfer.to_feet, transfer.to.inward, to_face.y, to_face + to_left * (h == 0 ? 0.14f : -0.14f), &hints.wall[h], &hints.wall_weight[h]);
				hints.foot_weight[h] = 0.85f * on_wall;
			} else {
				hints.foot[h] = _hang_foot(h, transfer.from_feet, transfer.from_inward, from_face.y, from_face + from_left * (h == 0 ? 0.14f : -0.14f), &hints.wall[h], &hints.wall_weight[h]);
				hints.foot_weight[h] = 0.85f * (1.0f - off_wall);
			}
		}
	} else if (styled) {
		// Milestone 153 (decision 0290): winding up, the body drawn in to the wall and up a little (the arms bending, the
		// legs coiled on the wall); springing, it lets go and throws its hands to the ledge ahead of it, the leading one
		// first (going down, with the body; turning back, once it has turned), the feet pushing off the wall and braced
		// again as it is caught.
		const float coil = u < lead_in ? smooth(u / MAX(lead_in, 1e-4f)) : 1.0f - smooth(x / LEAP_PUSH);
		body_offset = (transfer.from_inward * 0.07f + UP * (transfer.how == TRANSFER_JUMP_DOWN ? 0.03f : 0.06f)) * coil;
		const float brace = hang_brace_height > 0.0f ? hang_brace_height : 0.35f;
		const Vector3 from_left = UP.cross(transfer.from_inward).normalized();
		const Vector3 from_face = transfer.from_feet + transfer.from_inward * (radius + 0.02f) + UP * brace;
		const Vector3 to_face = transfer.to_feet + transfer.to.inward * (radius + 0.02f) + UP * brace;
		const float off_wall = smooth(CLAMP((x - 0.1f) / 0.22f, 0.0f, 1.0f));
		const float on_wall = smooth(CLAMP((x - 0.72f) / 0.28f, 0.0f, 1.0f));
		for (int h = 0; h < 2; h++) {
			const bool lead = h == transfer.lead;
			float k;
			if (transfer.how == TRANSFER_JUMP_DOWN) {
				k = w;
			} else if (transfer.how == TRANSFER_JUMP_BACK) {
				k = smooth(CLAMP((x - (lead ? 0.35f : 0.42f)) / 0.5f, 0.0f, 1.0f));
			} else {
				k = smooth(CLAMP((x - (lead ? 0.06f : 0.14f)) / (lead ? 0.8f : 0.8f), 0.0f, 1.0f));
			}
			const float arc = Math::sin(k * float(Math::PI));
			hints.hand[h] = transfer.from_hands[h].lerp(to_hands[h], k) - inward * (0.18f * arc) + UP * (0.08f * arc);
			hints.hand_weight[h] = 1.0f;
			hints.hand_grip[h] = (k <= 0.0f || k >= 1.0f) ? 1.0f : 0.0f;
			hints.hand_reach[h] = k <= 0.0f ? 1.0f : k;
			hints.hold_normal[h] = k < 0.5f ? transfer.from_normal : to_normal;
			hints.hold_lip[h] = k < 0.5f ? transfer.from_lip[h] : transfer.to_lip[h];
			hints.hold[h] = k < 0.5f ? transfer.from_hands[h] : to_hands[h];
			// (milestone 195: on the stone found at each end, as the hang's: the ankle out from it, not on its plane)
			if (on_wall > 0.0f) {
				hints.foot[h] = _hang_foot(h, transfer.to_feet, transfer.to.inward, to_face.y, to_face + to_left * (h == 0 ? 0.14f : -0.14f), &hints.wall[h], &hints.wall_weight[h]);
				hints.foot_weight[h] = 0.85f * on_wall;
			} else {
				hints.foot[h] = _hang_foot(h, transfer.from_feet, transfer.from_inward, from_face.y, from_face + from_left * (h == 0 ? 0.14f : -0.14f), &hints.wall[h], &hints.wall_weight[h]);
				hints.foot_weight[h] = 0.85f * (1.0f - off_wall);
			}
		}
	}
	if (reach_up) {
		// Milestone 151 (decision 0282): hand over hand — the leading hand off its hold and up to the ledge (out from the
		// wall on the way), then the body pulled up while the other follows; the feet stepping up the wall in turn, the
		// foot opposite the leading hand first, each off the wall as it steps.
		const float brace = hang_brace_height > 0.0f ? hang_brace_height : 0.35f;
		for (int h = 0; h < 2; h++) {
			const bool lead = h == transfer.lead;
			const float a0 = pulled ? (lead ? 0.3f : 0.68f) : (lead ? 0.0f : 0.42f);
			const float a1 = pulled ? (lead ? 0.72f : 0.95f) : (lead ? 0.45f : 0.85f);
			const float k = smooth(CLAMP((u - a0) / (a1 - a0), 0.0f, 1.0f));
			const float arc = Math::sin(k * float(Math::PI));
			hints.hand[h] = transfer.from_hands[h].lerp(to_hands[h], k) - inward * (0.12f * arc) + UP * (0.05f * arc);
			hints.hand_weight[h] = 1.0f;
			hints.hand_grip[h] = (k <= 0.0f || k >= 1.0f) ? 1.0f : 0.0f;
			hints.hand_reach[h] = k <= 0.0f ? 1.0f : k;
			hints.hold_normal[h] = k < 0.5f ? transfer.from_normal : to_normal;
			hints.hold_lip[h] = k < 0.5f ? transfer.from_lip[h] : transfer.to_lip[h];
			hints.hold[h] = k < 0.5f ? transfer.from_hands[h] : to_hands[h];
			const float f0 = pulled ? (lead ? 0.3f : 0.0f) : (lead ? 0.55f : 0.3f);
			const float f1 = pulled ? (lead ? 0.7f : 0.38f) : (lead ? 0.95f : 0.68f);
			const float j = smooth(CLAMP((u - f0) / (f1 - f0), 0.0f, 1.0f));
			// (milestone 204: no higher over the body's feet than FOOT_HIGH_STEP above the brace — stepped up ahead of the body,
			// a foot had folded the leg against the wall and the knee had swung out sideways in a frame)
			const float y = MIN(Math::lerp(transfer.from_feet.y, transfer.to_feet.y, j), feet.y + FOOT_HIGH_STEP) + brace;
			const Vector3 wall = _hang_foot(h, feet, inward, y, Vector3(face.x, y, face.z) + left * (h == 0 ? 0.14f : -0.14f), &hints.wall[h], &hints.wall_weight[h]);
			hints.foot[h] = wall - inward * (0.14f * Math::sin(j * float(Math::PI)));
			hints.foot_weight[h] = 0.85f;
		}
	} else if (reach_side) {
		// Milestone 152 (decision 0285): across, hand over hand — the leading hand (on the side the body goes) out from the
		// wall to the other ledge's near end and holding it there while the body swings across under the hands; then it
		// moves on to its place on the ledge and the other hand follows to the near end. The feet step across the wall,
		// the leading side's first, each off the wall as it steps.
		const float brace = hang_brace_height > 0.0f ? hang_brace_height : 0.35f;
		const float s = (transfer.to.edge - transfer.from_feet).dot(UP.cross(transfer.from_inward).normalized()) >= 0.0f ? 1.0f : -1.0f;
		const Vector3 grab = to_hands[transfer.lead] - to_left * (s * (transfer.to.spread + MIN(0.16f, transfer.to.spread))); // the near end, where the lead hand takes it first
		for (int h = 0; h < 2; h++) {
			if (h == transfer.lead) {
				const float k = smooth(CLAMP((u - (pulled_side ? 0.2f : 0.0f)) / 0.4f, 0.0f, 1.0f));
				const float arc = Math::sin(k * float(Math::PI));
				const Vector3 first = transfer.from_hands[h].lerp(grab, k) - inward * (0.12f * arc) + UP * (0.06f * arc);
				const float k2 = smooth(CLAMP((u - (pulled_side ? 0.62f : 0.55f)) / 0.25f, 0.0f, 1.0f));
				hints.hand[h] = first.lerp(to_hands[h], k2);
				hints.hand_grip[h] = ((k <= 0.0f || k >= 1.0f) && (k2 <= 0.0f || k2 >= 1.0f)) ? 1.0f : 0.0f;
				hints.hand_reach[h] = (k > 0.0f && k < 1.0f) ? k : ((k2 > 0.0f && k2 < 1.0f) ? k2 : 1.0f);
				hints.hold_normal[h] = k < 0.5f ? transfer.from_normal : to_normal;
				hints.hold_lip[h] = k < 0.5f ? transfer.from_lip[h] : transfer.to_lip[h];
				hints.hold[h] = k < 0.5f ? transfer.from_hands[h] : (k2 < 0.5f ? grab : to_hands[h]);
			} else {
				// (milestone 204: pulled across, the trailing hand over 0.6-0.95 — over 0.68-0.96 its forearm had spun at 2,270 °/s)
				const float k = pulled_side ? smooth(CLAMP((u - 0.6f) / 0.35f, 0.0f, 1.0f)) : smooth(CLAMP((u - 0.62f) / 0.28f, 0.0f, 1.0f));
				const float arc = Math::sin(k * float(Math::PI));
				hints.hand[h] = transfer.from_hands[h].lerp(to_hands[h], k) - inward * (0.1f * arc) + UP * (0.05f * arc);
				hints.hand_grip[h] = (k <= 0.0f || k >= 1.0f) ? 1.0f : 0.0f;
				hints.hand_reach[h] = k <= 0.0f ? 1.0f : k;
				hints.hold_normal[h] = k < 0.5f ? transfer.from_normal : to_normal;
				hints.hold_lip[h] = k < 0.5f ? transfer.from_lip[h] : transfer.to_lip[h];
				hints.hold[h] = k < 0.5f ? transfer.from_hands[h] : to_hands[h];
			}
			hints.hand_weight[h] = 1.0f;
			const bool trail = h != transfer.lead;
			const float f0 = pulled_side ? (trail ? 0.4f : 0.05f) : (trail ? 0.58f : 0.3f);
			const float f1 = pulled_side ? (trail ? 0.75f : 0.4f) : (trail ? 0.92f : 0.62f);
			const float j = smooth(CLAMP((u - f0) / (f1 - f0), 0.0f, 1.0f));
			const Vector3 base = transfer.from_feet.lerp(transfer.to_feet, j);
			const Vector3 at = base + inward * (radius + 0.02f);
			const float y = MIN(base.y, feet.y + FOOT_HIGH_STEP) + brace; // (milestone 204, as up)
			const Vector3 wall = _hang_foot(h, base, inward, y, Vector3(at.x, y, at.z) + left * (h == 0 ? 0.14f : -0.14f), &hints.wall[h], &hints.wall_weight[h]);
			hints.foot[h] = wall - inward * (0.12f * Math::sin(j * float(Math::PI)));
			hints.foot_weight[h] = 0.85f;
		}
	}
	hints.progress = 0.0f;
	hints.lean = 0.0f;
	hints.hips_drop = 0.0f;
	hints.body_offset = body_offset;
	hints.clip.unref();
	if (transfer.t >= 1.0) {
		transfer.active = false;
		ledge = transfer.to;
		hang_feet = transfer.to_feet;
		const Node3D *collider = ObjectDB::get_instance<Node3D>(ledge.collider);
		collider_start = collider ? collider->get_global_transform() : Transform3D();
		if (jump) {
			// Milestone 152 (decision 0289): climbing from hold to hold, a push held through a leap up goes on climbing too
			// (free-running up a front: over the top at its end).
			push_armed = hang_reach_up > 0.0f && transfer.how == TRANSFER_JUMP_UP;
		} else if (reach_up || reach_side) {
			push_armed = true; // a push held through the reach goes on climbing (over the top, if it is the last ledge)
		}
		emit_signal(SNAME("hang_transferred"), _ledge_dict(ledge), transfer.how);
	}
}

// Milestone 203 (decision 0345): how far up a leap carries the body with leap_push_force — the push over LEAP_PUSH_MAX, its
// force a half sine peaking at leap_push_force body weights (the hips' acceleration (F - 1) g there: the speed off it
// sqrt(4 d a / pi)), then the flight; less the settle into the hang.
float FellowTraversal3D::_leap_reach_max() const {
	if (leap_push_force <= 0.0f) {
		return 1e6f;
	}
	const float g = leap_gravity > 0.0f ? leap_gravity : 9.81f;
	const float v2 = 4.0f * LEAP_PUSH_MAX * (leap_push_force - 1.0f) * g / float(Math::PI);
	// (milestone 204: less the settle into the hang — the dead point is that far over the hang — as _start_transfer's)
	const LeapTiming &l = leap_timing[LEAP_UP];
	const float f_rel = MAX(l.hands.x, l.hands.z);
	const float f_cat = MAX(MAX(l.hands.y, l.hands.w), f_rel + 0.05f);
	const float settle = leap_gravity > 0.0f ? CLAMP(_sample(l.progress, f_cat) * l.reach + _sample(l.lift, f_cat) - l.reach, 0.05f, 0.5f) : 0.0f;
	return LEAP_PUSH_MAX + v2 / (2.0f * g) - settle - 0.03f;
}

// Milestone 203 (decision 0345): a ledge's top a body can stand on — at least STEP_MIN_DEPTH deep (a ray down onto it
// that far in from the edge finds it within 5 cm of the edge's height, facing up) — and where the body's feet are when it
// stands there: STEP_OFF out from the wall's face over the top (r_face: that face at the edge's height), on the top; with
// room for a slim body over it.
bool FellowTraversal3D::_step_stand(const Ledge &p_ledge, Vector3 &r_feet, Vector3 *r_face) const {
	CollisionObject3D *body = _get_body();
	if (!body || body->get_world_3d().is_null() || p_ledge.inward == Vector3()) {
		return false;
	}
	PhysicsDirectSpaceState3D *space = body->get_world_3d()->get_direct_space_state();
	HashSet<RID> exclude;
	exclude.insert(body->get_rid());
	const Vector3 in = flat(p_ledge.inward).normalized();
	PhysicsDirectSpaceState3D::RayParameters q;
	q.exclude = exclude;
	q.collision_mask = collision_mask;
	PhysicsDirectSpaceState3D::RayResult r;
	q.from = p_ledge.edge + in * STEP_MIN_DEPTH + UP * 0.3f;
	q.to = p_ledge.edge + in * STEP_MIN_DEPTH - UP * 0.1f;
	if (!space->intersect_ray(q, r) || r.normal.y < 0.7f || Math::abs(r.position.y - p_ledge.edge.y) > 0.05f) {
		return false;
	}
	// The wall's face over the top: a ray in along it, a little over the top.
	q.from = p_ledge.edge - in * 0.2f + UP * 0.25f;
	q.to = p_ledge.edge + in * 1.0f + UP * 0.25f;
	Vector3 face = p_ledge.edge + in * 1.0f;
	if (space->intersect_ray(q, r)) {
		face = r.position;
	}
	face.y = p_ledge.edge.y;
	const float depth = (face - p_ledge.edge).dot(in);
	if (depth < STEP_MIN_DEPTH) {
		return false;
	}
	Vector3 feet = face - in * (STEP_OFF - STEP_HIPS_BACK);
	feet.y = p_ledge.edge.y;
	// (a slim body standing there, in front of the face: from a hand over the top to over the head)
	Vector3 slim = face - in * 0.16f;
	slim.y = p_ledge.edge.y + 0.1f;
	if (!_capsule_free(slim, 0.12f, height - 0.15f, exclude)) {
		return false;
	}
	r_feet = feet;
	if (r_face) {
		*r_face = face;
	}
	return true;
}

// Milestone 203 (decision 0345): the step up under way — the body's feet eased from rest to rest through its phases (pulled
// up, pressed up with a foot on the top, stood up, reached, hung from the next hold); the hands on the hold, then pressing
// on its top, then up the wall's face to the next hold; the feet walking up the wall, then onto the top one after the
// other, then braced on the wall again under the next hold; the eyes on the hold, then on the next.
void FellowTraversal3D::_step_up_step(double p_delta) {
	CollisionObject3D *body = _get_body();
	if (!body) {
		_end_hang(false);
		return;
	}
	transfer.t += p_delta / transfer.duration;
	const float u = float(MIN(transfer.t, 1.0));
	int i = 0;
	while (i < 4 && u > transfer.s_end[i]) {
		i++;
	}
	const float start = i == 0 ? 0.0f : transfer.s_end[i - 1];
	const float tau = CLAMP((u - start) / MAX(1e-4f, transfer.s_end[i] - start), 0.0f, 1.0f);
	const float k = smooth(tau);
	const Vector3 in = flat(transfer.from_inward).normalized();
	const Vector3 to_in = flat(transfer.to.inward).normalized();
	const float a_y = transfer.from_edge.y;
	// The body's place at the phases' ends: hanging, pulled in to the wall, pressed up over the top, standing, reaching,
	// hanging from the next hold — out from the face by the hips' gap (STEP_PULL_GAP, STEP_PRESS_GAP: the hips below the
	// top stay clear of the hold that stands out from the face; standing they come in to STEP_OFF only once both feet are
	// on the top: a leg below it would pass through it).
	const Vector3 stand = transfer.stand_feet;
	auto out_by = [&](const Vector3 &p_at, float p_hips_gap) {
		return p_at + in * ((p_at - transfer.face).dot(-in) - (p_hips_gap - STEP_HIPS_BACK));
	};
	const Vector3 at[6] = {
		transfer.from_feet,
		out_by(transfer.from_feet, STEP_PULL_GAP),
		out_by(transfer.from_feet.lerp(stand, 0.8f), STEP_PRESS_GAP),
		stand,
		stand,
		transfer.to_feet,
	};
	const float kh = i == 2 ? smooth(CLAMP((tau - 0.35f) / 0.65f, 0.0f, 1.0f)) : k;
	Vector3 feet = at[i].lerp(at[i + 1], kh);
	feet.y = a_y + Math::lerp(transfer.s_feet[i], transfer.s_feet[i + 1], k);
	const Vector3 inward = i < 4 ? in : in.slerp(to_in, k).normalized();
	_place(body, feet, inward, p_delta);
	hang_feet = feet;
	const Vector3 left = UP.cross(inward).normalized();
	const Vector3 from_left = UP.cross(in).normalized();
	const Vector3 to_left = UP.cross(to_in).normalized();
	hints.active = true;
	hints.kind = KIND_HANG;
	hints.slide = 0.0f;
	hints.inward = inward;
	hints.left = left;
	hints.progress = 0.0f;
	// (the torso tipped to the wall as the chest comes to the edge, over the hands as they press, standing over the feet)
	const float leans[6] = { 0.0f, 0.15f, STEP_LEAN + 0.05f, STEP_LEAN, STEP_LEAN, 0.0f };
	hints.lean = Math::lerp(leans[i], leans[i + 1], k);
	hints.hips_drop = 0.0f;
	hints.body_offset = Vector3();
	hints.clip.unref();
	hints.air_reach = false;
	hints.foot_clear = true;
	const Vector3 to_hands[2] = {
		transfer.to.edge + to_left * transfer.to.spread + transfer.to.inward * HOLD_IN + UP * HOLD_UP,
		transfer.to.edge - to_left * transfer.to.spread + transfer.to.inward * HOLD_IN + UP * HOLD_UP,
	};
	const Vector3 to_normal = transfer.to.top_normal.y > 0.3f ? transfer.to.top_normal : UP;
	const float depth = MAX(0.0f, (transfer.face - transfer.from_edge).dot(in));
	const float brace = hang_brace_height > 0.0f ? hang_brace_height : 0.35f;
	const int lead = transfer.lead;
	for (int h = 0; h < 2; h++) {
		const bool first = h == lead;
		const float side = h == 0 ? 1.0f : -1.0f;
		// Up the wall: the palm on its face at the head's height.
		const Vector3 on_face = Vector3(transfer.face.x, MAX(a_y + 0.15f, feet.y + 1.55f), transfer.face.z) - in * 0.03f + from_left * (side * 0.22f);
		Vector3 hand = transfer.from_hold_hands[h];
		float grip = 1.0f;
		float reach = 1.0f;
		bool on_next = false;
		float press_w = 0.0f; // the elbow up and back: pressing on the hold
		if (i == 1) {
			// (pressing on the hold where the hand holds it: the fingers over its edge, the palm on its top)
			press_w = smooth(MIN(1.0f, tau * 2.5f));
		} else if (i == 2) {
			// (off the hold and up the face: between holds for the pose — its grip eased off, the hand on its way)
			const float kh = smooth(CLAMP((tau - (first ? 0.2f : 0.4f)) / 0.45f, 0.0f, 1.0f));
			hand = transfer.from_hold_hands[h].lerp(on_face, kh) - in * (0.06f * Math::sin(kh * float(Math::PI)));
			// (the grip eased off as the body rises over the hands, to nothing as the hand leaves: held to its hold at once,
			// the body's fit to the arms' reach had pinned the hips under the hold, then let them go at 2 m/s — 2.8 body weights)
			grip = kh <= 0.0f ? 1.0f - smooth(CLAMP(tau / (first ? 0.2f : 0.4f), 0.0f, 1.0f)) : 0.0f;
			reach = kh <= 0.0f ? 1.0f : kh;
			press_w = 1.0f - kh;
		} else if (i == 3) {
			const float kh = smooth(CLAMP((tau - (first ? 0.0f : 0.35f)) / 0.6f, 0.0f, 1.0f));
			hand = on_face.lerp(to_hands[h], kh) - in * (0.08f * Math::sin(kh * float(Math::PI)));
			grip = kh >= 1.0f ? 1.0f : 0.0f;
			reach = kh >= 1.0f ? 1.0f : MAX(0.01f, kh);
			on_next = kh >= 0.5f;
		} else if (i == 4) {
			hand = to_hands[h];
			on_next = true;
		}
		hints.hand[h] = hand;
		hints.hand_weight[h] = 1.0f;
		hints.hand_grip[h] = grip;
		hints.hand_reach[h] = reach;
		// (pressing, the elbows up and back; up the face, down and out from it — not into the stone)
		hints.hand_pole[h] = press_w > 0.0f ? (-in * 0.5f + UP * 0.5f + from_left * (side * 0.4f)) : (-in * 0.4f - UP * 0.5f + from_left * (side * 0.6f));
		hints.hand_pole_weight[h] = press_w > 0.0f ? press_w : ((i == 2 || i == 3) ? 1.0f : 0.0f);
		hints.hold_normal[h] = on_next ? to_normal : transfer.from_normal;
		hints.hold_lip[h] = on_next ? transfer.to_lip[h] : transfer.from_lip[h];
		hints.hold[h] = on_next ? to_hands[h] : transfer.from_hold_hands[h];
		// The feet: braced on the wall as the body goes up it; the leading one (the other side's) onto the top as the body
		// presses up, the other as it stands; both back on the wall under the next hold as it hangs from it.
		const bool step_first = h != lead;
		// (on the top on the balls of the feet, the heels over its edge: the ankle STEP_ANKLE_OFF out from the face)
		Vector3 top_foot = transfer.face - in * STEP_ANKLE_OFF + from_left * (side * 0.11f);
		top_foot.y = a_y + 0.09f;
		const Vector3 face_pt = feet + inward * (radius + 0.02f) + UP * brace;
		Vector3 wall_foot = _hang_foot(h, feet, inward, face_pt.y, face_pt + left * (side * 0.14f), &hints.wall[h], &hints.wall_weight[h]);
		float on_top = 0.0f;
		if (i == 1) {
			// (once the hips are near the top's height: a foot onto it from lower folds the hip past its range)
			on_top = step_first ? smooth(CLAMP((tau - 0.45f) / 0.55f, 0.0f, 1.0f)) : 0.0f;
		} else if (i == 2) {
			// (the other foot up while the body is still out from the face, before it comes in over the top)
			on_top = step_first ? 1.0f : smooth(CLAMP(tau / 0.38f, 0.0f, 1.0f));
		} else if (i == 3) {
			on_top = 1.0f;
		} else if (i == 4) {
			on_top = 1.0f - smooth(CLAMP((tau - (step_first ? 0.0f : 0.25f)) / 0.6f, 0.0f, 1.0f));
		}
		Vector3 foot = wall_foot;
		if (on_top > 0.0f) {
			// (up the face and out round the hold's edge, then in onto its top: a straight way had gone through the hold; a
			// knee lifted to the side; on the top the knee kept off the face over it)
			const Vector3 top_at = top_foot + UP * (i >= 3 ? MAX(0.0f, feet.y - stand.y) : 0.0f);
			Vector3 round = transfer.from_edge - in * 0.12f + from_left * (side * 0.11f);
			round.y = a_y + 0.12f;
			foot = on_top < 0.5f ? wall_foot.lerp(round, smooth(on_top * 2.0f)) : round.lerp(top_at, smooth(on_top * 2.0f - 1.0f));
			const Vector3 face_pt = transfer.face + UP * 0.5f;
			hints.wall[h] = hints.wall[h].lerp(face_pt, on_top);
			hints.wall_weight[h] = Math::lerp(hints.wall_weight[h], 1.0f, on_top);
		}
		hints.foot[h] = foot;
		hints.foot_weight[h] = 0.9f;
		hints.foot_follow[h] = 1.0f;
		// (a foot stepped up onto the top at the hip's height: the knee up and out to the side, not into the stone)
		hints.foot_pole[h] = UP * 0.6f + from_left * (side * 0.7f) - in * 0.1f;
		// (the knee up and out over a foot on the top while the body is below it; eased off as the leg straightens to stand —
		// standing, a knee led up or out bends sideways)
		hints.foot_pole_weight[h] = i == 1 ? on_top : (i == 2 ? on_top * (1.0f - smooth(CLAMP((tau - 0.5f) / 0.5f, 0.0f, 1.0f))) : 0.0f);
		hints.sole[h] = Vector3(top_foot.x, a_y, top_foot.z);
		hints.sole_weight[h] = smooth(CLAMP((on_top - 0.5f) * 4.0f, 0.0f, 1.0f));
	}
	const Vector3 look_from = (transfer.from_hold_hands[0] + transfer.from_hold_hands[1]) * 0.5f + UP * 0.1f;
	const Vector3 look_to = (to_hands[0] + to_hands[1]) * 0.5f;
	// (the eyes from the hold to the next as the body stands up)
	hints.look = i < 2 ? look_from : (i == 2 ? look_from.lerp(look_to, k) : look_to);
	// (close against the wall the next hold is two metres straight up: the head tips back only as far as a neck goes —
	// the eyes do the rest)
	hints.look_weight = i < 2 ? 1.0f : 0.6f;
	if (transfer.t >= 1.0) {
		transfer.active = false;
		ledge = transfer.to;
		hang_feet = transfer.to_feet;
		const Node3D *collider = ObjectDB::get_instance<Node3D>(ledge.collider);
		collider_start = collider ? collider->get_global_transform() : Transform3D();
		push_armed = true; // (as a reach: a push held through it goes on climbing)
		emit_signal(SNAME("hang_transferred"), _ledge_dict(ledge), transfer.how);
	}
}

bool FellowTraversal3D::_start_hang(const Ledge &p_ledge, bool p_step) {
	CollisionObject3D *body = _get_body();
	if (!body || !hang || p_ledge.inward == Vector3()) {
		return false;
	}
	// Milestone 152 (decision 0286): with hold_min_width, both hands must fit on it (a narrow hold: hung from its middle).
	Ledge hold = p_ledge;
	if (hold_min_width > 0.0f && !_fit_hold(hold)) {
		return false;
	}
	const Vector3 feet = _hang_feet_of(hold);
	HashSet<RID> exclude;
	exclude.insert(body->get_rid());
	if (!_capsule_free(feet + UP * 0.02f, radius * 0.95f, height - 0.04f, exclude)) {
		return false;
	}
	ledge = hold;
	ledge.kind = KIND_HANG;
	action = KIND_HANG;
	start_xf = body->get_global_transform();
	start_feet = _feet_of(start_xf);
	hang_feet = feet;
	time = 0.0;
	duration = 1.0;
	hold_time = 0.0;
	shimmy_phase = 0.0f;
	shimmy_velocity = 0.0f;
	climb_requested = false;
	release_requested = false;
	push_armed = false;
	jump_requested = false;
	transfer.active = false;
	remap = false;
	corner_wait = 0.0;
	const Node3D *collider = ObjectDB::get_instance<Node3D>(ledge.collider);
	collider_start = collider ? collider->get_global_transform() : Transform3D();
	active = true;
	global_stats.hangs.increment();
	emit_signal(SNAME("hang_started"), _ledge_dict(ledge));
	if (p_step) {
		_step_hang(0.0); // the pose's targets from this frame
	}
	return true;
}

void FellowTraversal3D::_step_hang(double p_delta) {
	CollisionObject3D *body = _get_body();
	if (!body) {
		_end_hang(false);
		return;
	}
	hold_time += p_delta;
	// A moving collider carries the ledge.
	if (const Node3D *collider = ObjectDB::get_instance<Node3D>(ledge.collider)) {
		const Transform3D now = collider->get_global_transform();
		const Transform3D delta = now * collider_start.affine_inverse();
		if (!delta.is_equal_approx(Transform3D())) {
			ledge.edge = delta.xform(ledge.edge);
			const Vector3 i = flat(delta.basis.xform(ledge.inward));
			ledge.inward = i.length() > 1e-4f ? i.normalized() : ledge.inward;
		}
		collider_start = now;
	}
	if (transfer.active) {
		_step_transfer(p_delta);
		return;
	}
	Vector3 wish = intent;
	if (remap) {
		const Vector3 f = flat(intent);
		if (f.length() > 0.3f && f.normalized().dot(remap_from) > 0.7f) {
			wish = remap_to * f.length() + UP * intent.y;
		} else {
			remap = false;
		}
	}
	// Milestone 207 (decision 0349): with hang_side_dead_zone, a wish pushing in or up whose part along the edge is under
	// that share of its length goes straight in or up. The intent is a speed (a run's, 4.4 m/s), and the thresholds
	// below are absolute: a stick pushed at the wall with the camera 7 degrees off square to it read as along the edge
	// (over 0.5) — a jump along it, or a shimmy that way.
	if (hang_side_dead_zone > 0.0f) {
		const Vector3 side = UP.cross(ledge.inward).normalized();
		const float a = wish.dot(side);
		if (MAX(flat(wish).dot(ledge.inward), wish.y) > 0.0f && Math::abs(a) < hang_side_dead_zone * wish.length()) {
			wish -= side * a;
		}
	}
	if (jump_requested) {
		// Milestone 81: a jump to another ledge the way the controller wishes (nothing there: nothing happens).
		jump_requested = false;
		Ledge to;
		Vector3 control;
		int how = 0;
		if (hold_time > 0.25 && _find_jump(wish, to, control, how)) {
			if (how == TRANSFER_JUMP_CORNER) {
				// Milestone 149: round the corner, the wish held as it was goes on along the new edge (as after a corner).
				const Vector3 f = flat(intent);
				const float s = SIGN(wish.dot(UP.cross(ledge.inward).normalized()));
				remap = f.length() > 0.3f;
				remap_from = remap ? f.normalized() : Vector3();
				remap_to = UP.cross(to.inward).normalized() * s;
			}
			_start_transfer(to, control, how, how == TRANSFER_REACH_SIDE ? REACH_SIDE_DURATION : (how == TRANSFER_REACH_UP ? REACH_UP_DURATION : (how == TRANSFER_JUMP_UP ? 0.45 : (how == TRANSFER_JUMP_DOWN ? 0.4 : (how == TRANSFER_JUMP_DIAGONAL ? 0.55 : (how == TRANSFER_JUMP_BACK || how == TRANSFER_JUMP_CORNER ? 0.6 : 0.5))))));
			_step_transfer(p_delta);
			return;
		}
	}
	const Vector3 left = UP.cross(ledge.inward).normalized();
	// The controller's wish: along the edge (shimmy), into the wall or up (climb), away or down (let go).
	const float along = wish.dot(left);
	const float in = flat(wish).dot(ledge.inward);
	if (release_requested || wish.y < -0.5f || in < -0.6f) {
		_end_hang(false);
		return;
	}
	if (in < 0.3f) {
		push_armed = true; // the push that jumped at the wall let go of: the next one climbs
	}
	if (hold_time > 0.25 && (climb_requested || wish.y > 0.5f || (in > 0.6f && push_armed))) {
		climb_requested = false;
		// A mantle from here, if there is room on the top.
		// Climbing from hold to hold (milestone 151): onto what the hands hold, not a ledge under it that stands out more.
		Ledge l = _check(ledge.inward, true, 0.0f, hang_reach_up > 0.0f ? MAX(0.0f, ledge.edge.y - hang_feet.y - 0.25f) : -1.0f);
		last_check = l;
		if (l.kind == KIND_LOW || l.kind == KIND_HIGH) {
			l.out = ledge.out; // the body standing out from the edge stays out until it is over the top
			_end_hang(true);
			_start(l, 0.0f, true);
			return;
		}
	}
	// Milestone 151 (decision 0282): pushing up (or at the wall) with nothing to climb onto, hand over hand up to a ledge
	// within hang_reach_up (looked for again 0.2 s after a look in vain).
	reach_wait -= p_delta;
	if (hang_reach_up > 0.0f && hold_time > 0.25 && reach_wait <= 0.0 && (wish.y > 0.5f || in > 0.6f)) {
		Ledge to;
		Vector3 control;
		int how = 0;
		// Milestone 152 (decision 0285): pushing up and to the side, up and across to a ledge past this one's end.
		if (hang_reach_side > 0.0f && Math::abs(along) > 0.35f && _find_jump((left * SIGN(along) + UP).normalized(), to, control, how) && how == TRANSFER_REACH_SIDE) {
			_start_transfer(to, control, how, REACH_SIDE_DURATION);
			_step_transfer(p_delta);
			return;
		}
		if (_find_jump(UP, to, control, how) && (how == TRANSFER_REACH_UP || how == TRANSFER_REACH_SIDE)) {
			_start_transfer(to, control, how, how == TRANSFER_REACH_SIDE ? REACH_SIDE_DURATION : REACH_UP_DURATION);
			_step_transfer(p_delta);
			return;
		}
		reach_wait = 0.2;
	}
	// Along the edge, following it as it turns and steps; stopping where it ends (looked for half the body's width
	// ahead) or something is in the way.
	const float wanted = CLAMP(along, -1.0f, 1.0f) * shimmy_speed;
	shimmy_velocity = Math::move_toward(shimmy_velocity, wanted, float(p_delta) * 5.0f * MAX(shimmy_speed, 0.2f));
	if (Math::abs(shimmy_velocity) > 1e-3f && hold_time > 0.2) {
		const float step = shimmy_velocity * float(p_delta);
		Ledge ahead;
		Ledge next;
		HashSet<RID> exclude;
		exclude.insert(body->get_rid());
		// (Hanging out from the ledge, along it as far out.)
		const bool found = _probe_edge(ledge.edge, ledge.inward, step + SIGN(step) * radius * 0.6f, ahead) && _probe_edge(ledge.edge, ledge.inward, step, next);
		next.out = ledge.out;
		next.spread = ledge.spread;
		if (found && _capsule_free(_hang_feet_of(next) + UP * 0.02f, radius * 0.95f, height - 0.04f, exclude)) {
			shimmy_phase += Math::abs(step);
			if (next.collider != ledge.collider) {
				const Node3D *collider = ObjectDB::get_instance<Node3D>(next.collider);
				collider_start = collider ? collider->get_global_transform() : Transform3D();
			}
			ledge = next;
		} else {
			// Milestone 81: the ledge ends — round its corner, if it turns.
			Ledge to;
			Vector3 control;
			int how = 0;
			// Looked for again 0.2 s after a look in vain (4 us each).
			corner_wait -= p_delta;
			const bool look = wrap_corners && Math::abs(wanted) > 0.3f * shimmy_speed && corner_wait <= 0.0;
			if (look && !_find_corner(SIGN(step), to, control, how)) {
				corner_wait = 0.2;
			} else if (look) {
				_start_transfer(to, control, how, how == TRANSFER_OUTER_CORNER ? 0.7 : 0.5);
				const Vector3 f = flat(intent);
				remap = f.length() > 0.3f;
				remap_from = remap ? f.normalized() : Vector3();
				remap_to = UP.cross(to.inward).normalized() * SIGN(step);
				_step_transfer(p_delta);
				return;
			}
			// Milestone 152 (decision 0285): no corner — across a gap within hang_reach_side to a ledge to that side, hand over
			// hand (looked for again 0.2 s after a look in vain).
			reach_side_wait -= p_delta;
			if (hang_reach_side > 0.0f && Math::abs(wanted) > 0.3f * shimmy_speed && reach_side_wait <= 0.0) {
				if (_find_jump(left * SIGN(step), to, control, how) && how == TRANSFER_REACH_SIDE) {
					_start_transfer(to, control, how, REACH_SIDE_DURATION);
					_step_transfer(p_delta);
					return;
				}
				reach_side_wait = 0.2;
			}
			shimmy_velocity = 0.0f;
		}
	}
	hang_feet = _hang_feet_of(ledge);
	const float w = smooth(float(hold_time / 0.2));
	_place(body, start_feet.lerp(hang_feet, w), ledge.inward, p_delta);
	// The pose: both hands on the edge, stepping along it as the body moves; the feet against the wall.
	hints.active = true;
	hints.kind = KIND_HANG;
	// (milestone 196: the hands may slide along the edge; milestone 201: caught with the hands on, eased in — at once, the
	// catch's clip's hands had pulled them along the edge in a frame)
	hints.slide = hang_hands_on ? smooth(float(hold_time / AIM_FEET_SETTLE)) : 1.0f;
	hints.progress = 0.0f;
	hints.inward = ledge.inward;
	hints.left = left;
	const float stride = 0.3f;
	const float swing = Math::sin(shimmy_phase / stride * Math::PI);
	const float sgn = shimmy_velocity >= 0.0f ? 1.0f : -1.0f;
	const float stretch = 0.08f * swing * sgn * (ledge.spread / 0.24f); // (on a narrow hold, the hands step less)
	hints.hand[0] = ledge.edge + left * (ledge.spread + stretch) + ledge.inward * HOLD_IN + UP * HOLD_UP;
	hints.hand[1] = ledge.edge - left * (ledge.spread - stretch) + ledge.inward * HOLD_IN + UP * HOLD_UP;
	hints.hand_reach[0] = hints.hand_reach[1] = 1.0f;
	hints.hold[0] = hints.hand[0];
	hints.hold[1] = hints.hand[1];
	hints.hold_normal[0] = hints.hold_normal[1] = ledge.top_normal.y > 0.3f ? ledge.top_normal : UP;
	// Milestone 198 (decision 0340): the stone under each hand's hold, looked for again as the hand moves 5 cm along it.
	for (int s = 0; s < 2; s++) {
		const Vector3 at = hints.hand[s] - ledge.inward * HOLD_IN - UP * HOLD_UP;
		if (at.distance_to(lip_point[s]) > 0.05f) {
			lip_point[s] = at;
			lip_value[s] = _probe_lip(at, ledge.inward);
		}
		hints.hold_lip[s] = lip_value[s];
	}
	// (Milestone 201, decision 0343: caught at an aimed jump's top, the hands are on the hold already.)
	hints.hand_weight[0] = hints.hand_weight[1] = hang_hands_on ? 1.0f : w;
	hints.hand_grip[0] = hints.hand_grip[1] = 1.0f;
	hints.air_reach = false;
	hints.foot_clear = hang_hands_on && hold_time < AIM_FEET_SETTLE;
	// Milestone 154 (decision 0293): hanging, the eyes on the hold, along the ledge the way the controller wishes to go,
	// up the wall when it wishes to climb.
	{
		const float aside = CLAMP(wish.dot(left), -1.0f, 1.0f);
		const float up = CLAMP(wish.dot(ledge.inward) + wish.y, 0.0f, 1.0f);
		hints.look = ledge.edge + left * (0.9f * aside) + UP * (0.05f + 0.7f * up);
		hints.look_weight = hang_hands_on ? 1.0f : w;
	}
	const Vector3 face = ledge.edge - ledge.inward * 0.06f;
	for (int s = 0; s < 2; s++) {
		hints.foot[s] = Vector3(face.x, hang_feet.y + 0.35f, face.z) + left * (s == 0 ? 0.14f : -0.14f);
		hints.wall_weight[s] = 0.0f;
		if (hang_brace_height > 0.0f) {
			// Milestone 151: braced on the wall under the ledge.
			const float y = hang_feet.y + hang_brace_height;
			hints.foot[s] = _hang_foot(s, hang_feet, ledge.inward, y, Vector3(face.x, y, face.z) + left * (s == 0 ? 0.14f : -0.14f), &hints.wall[s], &hints.wall_weight[s]);
		}
		// (milestone 201, decision 0343: after an aimed jump's catch over AIM_FEET_SETTLE)
		hints.foot_weight[s] = 0.8f * (hang_hands_on ? smooth(float(hold_time / AIM_FEET_SETTLE)) : w);
		hints.foot_follow[s] = 1.0f;
	}
	hints.lean = 0.0f;
	hints.hips_drop = 0.0f;
	hints.body_offset = Vector3();
	hints.clip.unref();
}

void FellowTraversal3D::_end_hang(bool p_climbed) {
	active = false;
	hang_hands_on = false;
	transfer.active = false;
	hints.active = false;
	hints.hand_weight[0] = hints.hand_weight[1] = 0.0f;
	hints.hand_grip[0] = hints.hand_grip[1] = 0.0f;
	hints.look_weight = 0.0f;
	hints.foot_weight[0] = hints.foot_weight[1] = 0.0f;
	climb_requested = false;
	release_requested = false;
	cooldown = p_climbed ? 0.0 : 0.6; // let go: not caught by the same ledge at once
	if (!p_climbed) {
		if (CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(_get_body())) {
			cb->set_velocity(-ledge.inward * 0.6f);
		}
	}
	emit_signal(SNAME("hang_finished"), p_climbed);
}

bool FellowTraversal3D::try_hang(const Vector3 &p_direction) {
	if (active || !enabled || !hang) {
		return false;
	}
	CollisionObject3D *body = _get_body();
	Vector3 d = p_direction;
	if (const CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(body)) {
		if (d == Vector3()) {
			d = flat(intent).length() > 0.1f ? intent : cb->get_velocity();
		}
	}
	last_check = _check(d, true, 0.0f);
	if (last_check.inward == Vector3() || (last_check.kind != KIND_LOW && last_check.kind != KIND_HIGH && last_check.kind != KIND_BLOCKED)) {
		return false;
	}
	return _start_hang(last_check);
}

// Milestone 201 (decision 0343): a jump at a wall aimed at a hold it can hang from — the takeoff speed (m/s) that brings
// the body to its top AIM_CATCH_LIFT over its hang from the hold (the hands on it, the arms a little bent), under
// p_gravity; 0 where there is none in reach (or it needs more than p_max_speed). While the body rises the hands reach for
// the hold (the pose's IK), and at the top it is caught.
// Milestone 203 (decision 0345): the aim under way, for the controller steering the body in the air — the time since the
// takeoff, the catch's and the top's (s), where the body's feet will hang from the hold (hang_feet) and the hold's inward;
// empty when not aiming.
Dictionary FellowTraversal3D::get_aim_state() const {
	Dictionary d;
	if (!aim.active) {
		return d;
	}
	d["time"] = aim.time;
	d["catch_time"] = aim.catch_time;
	d["rise_time"] = aim.rise_time;
	d["hang_feet"] = _hang_feet_of(aim.ledge);
	d["inward"] = aim.ledge.inward;
	return d;
}

float FellowTraversal3D::aim_jump_at_hold(const Vector3 &p_direction, float p_gravity, float p_max_speed) {
	if (aim.active) {
		_cancel_aim();
	}
	if (active || !enabled || !hang || p_gravity <= 0.0f) {
		return 0.0f;
	}
	CollisionObject3D *body = _get_body();
	if (!body || !body->is_inside_tree()) {
		return 0.0f;
	}
	Vector3 d = p_direction;
	if (const CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(body)) {
		if (d == Vector3()) {
			d = flat(intent).length() > 0.1f ? intent : cb->get_velocity();
		}
	}
	// (the body runs at the wall as it rises: a wall up to AIM_REACH further than a reach)
	reach_extra = AIM_REACH;
	Ledge l = _check(d, true, 0.0f);
	reach_extra = 0.0f;
	last_check = l;
	// A hold it would hang from caught in the air: one it cannot climb, or any with hang_first.
	const bool climbable = l.kind == KIND_LOW || l.kind == KIND_HIGH;
	if (l.inward == Vector3() || !((l.kind == KIND_BLOCKED && (l.reason != "no room above" || _hands_room(l, 0.2f))) || (hang_first && climbable))) {
		return 0.0f;
	}
	Ledge hold = l;
	if (hold_min_width > 0.0f && !_fit_hold(hold)) {
		return 0.0f;
	}
	const Vector3 hang_at = _hang_feet_of(hold);
	HashSet<RID> exclude;
	exclude.insert(body->get_rid());
	if (!_capsule_free(hang_at + UP * 0.02f, radius * 0.95f, height - 0.04f, exclude)) {
		return 0.0f;
	}
	const Vector3 feet = _feet_of(body->get_global_transform());
	const float rise = MAX(hang_at.y + AIM_CATCH_LIFT - feet.y, AIM_MIN_RISE);
	// (stepped at the physics' rate, the speed taken off gravity each step before the body moves: the top half a step's
	// climb higher than the speed's v² / 2g)
	const float half = p_gravity * float(get_physics_process_delta_time()) * 0.5f;
	const float speed = Math::sqrt(half * half + 2.0f * p_gravity * rise) - half;
	if (p_max_speed > 0.0f && speed > p_max_speed) {
		return 0.0f;
	}
	aim.active = true;
	aim.ledge = hold;
	aim.time = 0.0;
	aim.rise_time = speed / p_gravity;
	aim.catch_time = MAX(speed - AIM_CATCH_SPEED, 0.05f) / p_gravity;
	const Vector3 left = UP.cross(hold.inward).normalized();
	const Vector3 face = hold.edge - hold.inward * 0.06f;
	for (int s = 0; s < 2; s++) {
		aim.lip[s] = _probe_lip(hold.edge + left * (s == 0 ? hold.spread : -hold.spread), hold.inward);
		// (the face a step up the wall puts a foot on: as a braced foot's, at the hang's knee height)
		const float y = hang_at.y + 0.6f;
		aim.wall_found[s] = 0.0f;
		_hang_foot(s, hang_at, hold.inward, y, Vector3(face.x, y, face.z), &aim.wall[s], &aim.wall_found[s]);
	}
	return speed;
}

void FellowTraversal3D::_cancel_aim() {
	aim.active = false;
	if (!active) {
		hints.active = false;
		hints.air_reach = false;
		hints.foot_clear = false;
		hints.hand_weight[0] = hints.hand_weight[1] = 0.0f;
		hints.look_weight = 0.0f;
	}
}

void FellowTraversal3D::_step_aim(double p_delta) {
	CollisionObject3D *body = _get_body();
	const CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(body);
	if (!body || !enabled || !hang) {
		_cancel_aim();
		return;
	}
	aim.time += p_delta;
	const Vector3 feet = _feet_of(body->get_global_transform());
	const Vector3 v = cb ? cb->get_velocity() : Vector3();
	// Given up: landed (a ceiling, a step), carried away from the hold, or long past the top.
	if ((cb && cb->is_on_floor() && aim.time > 0.1) || flat(aim.ledge.edge - feet).length() > radius + reach_distance + AIM_REACH + 0.5f || aim.time > aim.rise_time + AIM_LATE) {
		_cancel_aim();
		return;
	}
	// The top: caught, the hands on the hold.
	if (v.y <= AIM_CATCH_SPEED || aim.time >= aim.rise_time) {
		const Ledge hold = aim.ledge;
		aim.active = false;
		hang_hands_on = true;
		if (!_start_hang(hold)) {
			hang_hands_on = false;
			_cancel_aim();
		}
		return;
	}
	// Rising: the hands reach for the hold (the pose's IK in over the first AIM_REACH_IN of the rise, the hands homing
	// in on it over the rest), the eyes on it; the feet and the body the clip's and the controller's.
	const float p = CLAMP(float(aim.time / MAX(aim.catch_time, 1e-3)), 0.0f, 1.0f);
	const Vector3 left = UP.cross(aim.ledge.inward).normalized();
	hints.active = true;
	hints.kind = KIND_HANG;
	hints.air_reach = true;
	hints.slide = 0.0f;
	hints.progress = 0.0f;
	hints.inward = aim.ledge.inward;
	hints.left = left;
	const float in = smooth(MIN(1.0f, p / AIM_REACH_IN));
	// The hands' way: from in front of the chest up the wall's face to AIM_OUT out of the edge and AIM_UP over it, then in
	// over the top (blended from the arm's own place straight to the hold, a hand low by the wall had swung up through
	// the stone under the edge).
	const float up_face = smooth(MIN(1.0f, p / AIM_OVER));
	const float over = smooth(CLAMP((p - AIM_OVER) / (AIM_ON - AIM_OVER), 0.0f, 1.0f));
	for (int s = 0; s < 2; s++) {
		const Vector3 side = left * (s == 0 ? aim.ledge.spread : -aim.ledge.spread);
		hints.hold[s] = aim.ledge.edge + side + aim.ledge.inward * HOLD_IN + UP * HOLD_UP;
		const Vector3 chest = feet + UP * (height * 0.75f) + aim.ledge.inward * (radius + 0.05f) + side * 0.75f;
		const Vector3 above = hints.hold[s] - aim.ledge.inward * AIM_OUT + UP * AIM_UP;
		hints.hand[s] = chest.lerp(above, up_face).lerp(hints.hold[s], over);
		hints.hold_normal[s] = aim.ledge.top_normal.y > 0.3f ? aim.ledge.top_normal : UP;
		hints.hold_lip[s] = aim.lip[s];
		hints.hand_weight[s] = in;
		hints.hand_grip[s] = p >= AIM_ON ? 1.0f : 0.0f; // (on it: the fingers over the edge)
		// (the IK whole as it comes in — the clip's own arm may be elsewhere: Mixamo's start up a climbing wall has one hand
		// low on a hold — the hand turned to the edge, its fingers curling as they come over it)
		hints.hand_reach[s] = 1.0f;
		hints.foot_weight[s] = 0.0f;
		hints.wall[s] = aim.wall[s];
		hints.wall_weight[s] = aim.wall_found[s];
		hints.foot_follow[s] = 1.0f;
	}
	hints.foot_clear = true;
	hints.look = aim.ledge.edge + UP * 0.05f;
	hints.look_weight = in;
	hints.lean = 0.0f;
	hints.hips_drop = 0.0f;
	hints.body_offset = Vector3();
	hints.clip.unref();
}

// Milestone 75: ladders. One in reach: in front of it and going towards it (the feet along it), or on its top going
// over it (onto it from the floor it leads to).
FellowLadder3D *FellowTraversal3D::_find_ladder(const Vector3 &p_feet, const Vector3 &p_direction, bool p_in_air, float &r_h, bool &r_from_top) const {
	const Vector3 d = flat(p_direction);
	if (d.length() < 1e-3f) {
		return nullptr;
	}
	const Vector3 dn = d.normalized();
	for (FellowLadder3D *l : FellowLadder3D::get_all()) {
		if (!l->is_enabled() || !l->is_inside_tree()) {
			continue;
		}
		const Vector3 foot = l->get_foot();
		const Vector3 out = flat(l->get_outward());
		if (out.length() < 1e-3f) {
			continue;
		}
		const Vector3 outn = out.normalized();
		const float top = l->get_global_height();
		const Vector3 rel = p_feet - foot;
		const float h = rel.dot(l->get_up());
		const float a = rel.dot(l->get_across());
		const float o = rel.dot(outn);
		if (Math::abs(a) > l->get_width() * 0.5f + 0.25f) {
			continue;
		}
		if (o > 0.0f && o < radius + ladder_reach && h > -0.6f && h < top - 0.6f && dn.dot(-outn) > 0.7f) {
			r_h = MAX(h, 0.0f);
			r_from_top = false;
			return l;
		}
		if (!p_in_air && o < 0.1f && o > -(radius + ladder_reach + 0.3f) && Math::abs(h - top) < 0.35f && dn.dot(outn) > 0.7f) {
			r_h = MAX(0.0f, top - 1.2f);
			r_from_top = true;
			return l;
		}
	}
	return nullptr;
}

bool FellowTraversal3D::_start_ladder(FellowLadder3D *p_ladder, float p_h, bool p_from_top) {
	CollisionObject3D *body = _get_body();
	if (!body || !p_ladder) {
		return false;
	}
	_read_body_shape(body);
	action = KIND_LADDER;
	ladder_id = p_ladder->get_instance_id();
	ladder_h = p_h;
	ladder_from_top = p_from_top;
	start_xf = body->get_global_transform();
	start_feet = _feet_of(start_xf);
	time = 0.0;
	duration = 1.0;
	hold_time = 0.0;
	climb_requested = false;
	release_requested = false;
	active = true;
	global_stats.ladders.increment();
	emit_signal(SNAME("ladder_started"), p_ladder);
	_step_ladder(0.0); // the pose's targets from this frame
	return true;
}

void FellowTraversal3D::_step_ladder(double p_delta) {
	CollisionObject3D *body = _get_body();
	FellowLadder3D *l = ObjectDB::get_instance<FellowLadder3D>(ladder_id);
	if (!body || !l || !l->is_inside_tree() || !l->is_enabled()) {
		_end_ladder(false, Vector3());
		return;
	}
	hold_time += p_delta;
	const Vector3 foot = l->get_foot();
	const Vector3 up = l->get_up();
	const Vector3 out = flat(l->get_outward()).normalized();
	const float top = l->get_global_height();
	if (release_requested) {
		_end_ladder(false, out * 1.5f);
		return;
	}
	// Up or down: the controller's climb input, else its intent (up or towards the ladder: up).
	float input = climb_input;
	if (Math::abs(input) < 0.05f) {
		input = Math::abs(intent.y) > 0.05f ? intent.y : flat(intent).dot(-out);
	}
	input = CLAMP(input, -1.0f, 1.0f);
	if (hold_time > (ladder_from_top ? 0.6 : 0.25)) {
		ladder_h += input * ladder_speed * float(p_delta);
	}
	const float highest = MAX(0.0f, top - 1.0f); // the hands at the top
	if (ladder_h >= highest) {
		ladder_h = highest;
		// Going up at the top: off onto what is there (a mantle from the ladder).
		if (input > 0.1f && l->is_exit_at_top() && hold_time > 0.25) {
			const Ledge le = _check(-out, true, 0.0f);
			last_check = le;
			if (le.kind == KIND_LOW || le.kind == KIND_HIGH) {
				_end_ladder(true, Vector3());
				_start(le, 0.0f);
				return;
			}
		}
	}
	if (ladder_h <= 0.0f && input < -0.1f && hold_time > 0.25) {
		ladder_h = 0.0f;
		_place(body, foot + out * (radius + 0.12f), -out, p_delta);
		_end_ladder(false, Vector3());
		return;
	}
	ladder_h = MAX(ladder_h, 0.0f);
	const Vector3 target = foot + up * ladder_h + out * (radius + 0.12f);
	float w = smooth(float(hold_time / 0.3));
	Vector3 feet = start_feet.lerp(target, w);
	if (ladder_from_top) {
		// From the floor at its top: out over the edge first, at the floor's height, then down onto the ladder (the
		// capsule clear of the edge).
		const float u = float(CLAMP(hold_time / 0.6, 0.0, 1.0));
		const Vector3 over = Vector3(target.x, start_feet.y + 0.02f, target.z);
		feet = u < 0.5f ? start_feet.lerp(over, smooth(u / 0.5f)) : over.lerp(target, smooth((u - 0.5f) / 0.5f));
		w = smooth(u / 0.5f);
	}
	_place(body, feet, -out, p_delta);
	// The pose: the hands and feet on the rungs, a rung apart, changing over as it climbs.
	const Vector3 left = UP.cross(-out).normalized();
	const float spacing = MAX(l->get_rung_spacing() * l->get_global_transform().basis.get_column(1).length(), 0.05f);
	const int phase = int(Math::floor(ladder_h / spacing));
	hints.active = true;
	hints.kind = KIND_LADDER;
	hints.look_weight = 0.0f;
	hints.progress = top > 0.0f ? ladder_h / top : 0.0f;
	hints.inward = -out;
	hints.left = left;
	for (int s = 0; s < 2; s++) {
		const float lead = ((phase + s) % 2 == 0) ? spacing : 0.0f;
		const float side = s == 0 ? 1.0f : -1.0f;
		hints.hand[s] = foot + up * l->rung_near(ladder_h + 1.55f + lead) + left * (0.17f * side) + out * 0.04f;
		hints.hand_weight[s] = w;
		hints.foot[s] = foot + up * l->rung_near(ladder_h + 0.05f + lead) + left * (0.12f * side) + out * 0.1f;
		hints.foot_weight[s] = w;
		hints.foot_follow[s] = 0.0f;
	}
	hints.lean = 0.0f;
	hints.hips_drop = 0.0f;
	hints.body_offset = Vector3();
	hints.clip.unref();
}

void FellowTraversal3D::_end_ladder(bool p_at_top, const Vector3 &p_velocity) {
	active = false;
	hints.active = false;
	hints.hand_weight[0] = hints.hand_weight[1] = 0.0f;
	hints.hand_grip[0] = hints.hand_grip[1] = 0.0f;
	hints.look_weight = 0.0f;
	hints.foot_weight[0] = hints.foot_weight[1] = 0.0f;
	release_requested = false;
	cooldown = p_at_top ? 0.0 : 0.5;
	if (CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(_get_body())) {
		cb->set_velocity(p_velocity);
	}
	ladder_id = ObjectID();
	emit_signal(SNAME("ladder_finished"), p_at_top);
}

bool FellowTraversal3D::try_ladder() {
	if (active || !enabled) {
		return false;
	}
	CollisionObject3D *body = _get_body();
	if (!body) {
		return false;
	}
	_read_body_shape(body);
	const Transform3D bx = body->get_global_transform();
	Vector3 d = flat(intent).length() > 0.1f ? intent : -bx.basis.get_column(2);
	const CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(body);
	float h = 0.0f;
	bool from_top = false;
	FellowLadder3D *l = _find_ladder(_feet_of(bx), d, cb && !cb->is_on_floor(), h, from_top);
	return l && _start_ladder(l, h, from_top);
}

// Milestone 148 (decision 0276): climbing a wall's face. A ray from p_from along p_dir (the traversal's mask): where it
// hits, the face's normal (towards the ray's origin) and its object.
bool FellowTraversal3D::_probe_wall(const Vector3 &p_from, const Vector3 &p_dir, float p_length, Vector3 &r_point, Vector3 &r_normal, ObjectID &r_collider) const {
	CollisionObject3D *body = _get_body();
	if (!body || !body->is_inside_tree() || body->get_world_3d().is_null()) {
		return false;
	}
	PhysicsDirectSpaceState3D::RayParameters rq;
	rq.from = p_from;
	rq.to = p_from + p_dir * p_length;
	rq.exclude.insert(body->get_rid());
	rq.collision_mask = collision_mask;
	PhysicsDirectSpaceState3D::RayResult rr;
	if (!body->get_world_3d()->get_direct_space_state()->intersect_ray(rq, rr) || rr.normal == Vector3()) {
		return false;
	}
	r_point = rr.position;
	r_normal = rr.normal.normalized();
	r_collider = rr.collider_id;
	return true;
}

// A face is climbable on a layer of climb_mask, steeper than a ledge's top may be (else it is walked on), leaning over
// the body by no more than climb_max_overhang.
bool FellowTraversal3D::_climbable(const Vector3 &p_normal, ObjectID p_collider) const {
	if (p_normal.y > Math::cos(Math::deg_to_rad(max_ledge_slope)) || p_normal.y < -Math::sin(Math::deg_to_rad(climb_max_overhang))) {
		return false;
	}
	const Object *o = ObjectDB::get_instance(p_collider);
	if (!o) {
		return false;
	}
	bool valid = false;
	const Variant layer = o->get(SNAME("collision_layer"), &valid);
	return valid && layer.get_type() == Variant::INT && (uint32_t(int64_t(layer)) & climb_mask) != 0;
}

// The feet for a point on the face at the chest's height: below it, the upright capsule CLIMB_GAP off the face (its
// nearer end, on a face that leans).
Vector3 FellowTraversal3D::_climb_feet(const Vector3 &p_point, const Vector3 &p_normal) const {
	Vector3 nf = flat(p_normal);
	nf = nf.length() > 1e-3f ? nf.normalized() : Vector3(0, 0, 1);
	const Vector3 feet0 = p_point - UP * CLIMB_CHEST;
	const float da = (feet0 + UP * radius - p_point).dot(p_normal);
	const float db = (feet0 + UP * (height - radius) - p_point).dot(p_normal);
	return feet0 + nf * ((radius + CLIMB_GAP - MIN(da, db)) / MAX(nf.dot(p_normal), 0.2f));
}

// A climbable face in front of the body at its chest, within reach, facing it.
bool FellowTraversal3D::_find_climb(const Vector3 &p_direction, Vector3 &r_point, Vector3 &r_normal) const {
	CollisionObject3D *body = _get_body();
	if (!body) {
		return false;
	}
	const Transform3D bx = body->get_global_transform();
	Vector3 d = flat(p_direction);
	if (d.length() < 1e-3f) {
		d = flat(-bx.basis.get_column(2));
	}
	if (d.length() < 1e-3f) {
		return false;
	}
	d.normalize();
	const Vector3 chest = _feet_of(bx) + UP * CLIMB_CHEST;
	ObjectID collider;
	if (!_probe_wall(chest, d, radius + reach_distance, r_point, r_normal, collider) || !_climbable(r_normal, collider)) {
		return false;
	}
	const Vector3 nf = flat(r_normal);
	return nf.length() > 1e-3f && (-nf.normalized()).dot(d) >= Math::cos(Math::deg_to_rad(max_wall_angle));
}

// The face's top over the hands (where the hands' probe found no face): a ray down just behind where the face would be
// at their height finds ground to stand on; the edge the face found again under it; room on it, over the edge and in
// front of it as the ledge check asks (a slab's face leaning back from the body, which the ledge check takes for a
// slope, as well as a wall's).
bool FellowTraversal3D::_climb_top(Ledge &r_ledge) const {
	CollisionObject3D *body = _get_body();
	if (!body || !body->is_inside_tree() || body->get_world_3d().is_null()) {
		return false;
	}
	PhysicsDirectSpaceState3D *space = body->get_world_3d()->get_direct_space_state();
	const Vector3 n = climb_normal;
	Vector3 nf = flat(n);
	if (nf.length() < 1e-3f) {
		return false;
	}
	nf.normalize();
	const Vector3 inward = -nf;
	Vector3 t_up = UP - n * UP.dot(n);
	t_up.normalize();
	const Vector3 feet = _feet_of(body->get_global_transform());
	const Vector3 hands = climb_point + t_up * (hang_reach - CLIMB_CHEST);
	HashSet<RID> exclude;
	exclude.insert(body->get_rid());
	const float floor_y = Math::cos(Math::deg_to_rad(max_ledge_slope));
	for (const float in : { 0.25f, 0.5f }) {
		// From well over the hands (a slab's face leans back: under the top, the column is in front of it).
		const Vector3 column = hands + inward * in;
		PhysicsDirectSpaceState3D::RayParameters rq;
		rq.from = column + UP * 1.5f;
		rq.to = column - UP * hang_reach;
		rq.exclude = exclude;
		rq.collision_mask = collision_mask;
		PhysicsDirectSpaceState3D::RayResult rr;
		if (!space->intersect_ray(rq, rr) || rr.normal.y < floor_y || rr.position.y - feet.y > max_height + 0.5f) {
			continue;
		}
		const Vector3 top = rr.position;
		Vector3 face = top - inward * in;
		Vector3 face_normal = n;
		PhysicsDirectSpaceState3D::RayParameters fq;
		fq.from = top - inward * (in + radius + 0.6f) - UP * 0.06f;
		fq.to = fq.from + inward * (in + radius + 0.9f);
		fq.exclude = exclude;
		fq.collision_mask = collision_mask;
		PhysicsDirectSpaceState3D::RayResult fr;
		if (space->intersect_ray(fq, fr) && flat(fr.normal).length() > 0.6f) {
			face = fr.position;
			face_normal = fr.normal;
		}
		// The edge where the face's plane meets the top's, over the face's point (a slab's face leans back, a top may
		// slope away: the corner is higher than where either was found).
		Vector3 edge(face.x, top.y, face.z);
		{
			const float a00 = face_normal.dot(inward);
			const float a01 = face_normal.y;
			const float a10 = rr.normal.dot(inward);
			const float a11 = rr.normal.y;
			const float rhs = rr.normal.dot(top - face);
			const float det = a00 * a11 - a01 * a10;
			if (Math::abs(det) > 1e-4f) {
				const float along = -a01 * rhs / det;
				const float rise = a00 * rhs / det;
				if (Math::abs(along) < 0.5f && Math::abs(rise) < 0.5f) {
					edge = face + inward * along + UP * rise;
				}
			}
		}
		const float cr = radius * 0.95f;
		const float ch = height - 0.04f;
		Vector3 top_feet = edge + inward * (radius + 0.12f);
		bool room = false;
		PhysicsDirectSpaceState3D::RayParameters tq;
		tq.from = Vector3(top_feet.x, top.y + 0.5f, top_feet.z);
		tq.to = Vector3(top_feet.x, top.y - 0.5f, top_feet.z);
		tq.exclude = exclude;
		tq.collision_mask = collision_mask;
		tq.hit_from_inside = true;
		PhysicsDirectSpaceState3D::RayResult tr;
		if (space->intersect_ray(tq, tr) && tr.normal != Vector3() && tr.normal.y >= floor_y && Math::abs(tr.position.y - top.y) < 0.25f) {
			top_feet.y = tr.position.y;
			room = _capsule_free(top_feet + UP * 0.03f, cr, ch, exclude);
		}
		const Vector3 front = edge - inward * (radius + 0.03f);
		const bool lift = _capsule_free(Vector3(front.x, edge.y + 0.03f, front.z), cr, ch, exclude);
		const Vector3 over = edge + inward * (radius * 0.5f);
		const bool over_free = _capsule_free(Vector3(over.x, edge.y + 0.03f, over.z), cr, ch, exclude);
		r_ledge = Ledge();
		r_ledge.edge = edge;
		r_ledge.inward = inward;
		r_ledge.top_normal = rr.normal;
		r_ledge.collider = rr.collider_id;
		r_ledge.height = edge.y - feet.y;
		r_ledge.target = top_feet;
		r_ledge.face_lean = MAX(0.0f, face_normal.y / MAX(flat(face_normal).length(), 0.2f));
		if (room && lift && over_free) {
			r_ledge.kind = r_ledge.height <= low_max_height ? KIND_LOW : KIND_HIGH;
		} else {
			r_ledge.kind = KIND_BLOCKED;
			r_ledge.reason = !lift ? "no room above" : (!room ? "no room on top" : "no room over the edge");
		}
		return true;
	}
	return false;
}

// Milestone 150 (decision 0281): how far out from its gap the capsule must stand at a point on the face to be free —
// a string course or a cornice standing out of the wall over or under the chest's point, the top of a plinth the wall
// steps back from — in steps of CLIMB_OUT_STEP up to CLIMB_OUT_MAX; -1 where it is not free even there.
float FellowTraversal3D::_climb_clearance(const Vector3 &p_point, const Vector3 &p_normal, const HashSet<RID> &p_exclude) const {
	Vector3 nf = flat(p_normal);
	if (nf.length() < 1e-3f) {
		return -1.0f;
	}
	nf.normalize();
	const Vector3 feet = _climb_feet(p_point, p_normal);
	for (float k = 0.0f; k <= CLIMB_OUT_MAX + 1e-4f; k += CLIMB_OUT_STEP) {
		if (_capsule_free(feet + nf * k + UP * 0.02f, radius * 0.95f, height - 0.04f, p_exclude)) {
			return k;
		}
	}
	return -1.0f;
}

bool FellowTraversal3D::_start_climb(const Vector3 &p_point, const Vector3 &p_normal) {
	CollisionObject3D *body = _get_body();
	if (!body) {
		return false;
	}
	_read_body_shape(body);
	action = KIND_CLIMB;
	climb_point = p_point;
	climb_normal = p_normal;
	climb_facing = -flat(p_normal).normalized();
	climb_travel = 0.0f;
	climb_hold = false;
	lunge.active = false;
	start_xf = body->get_global_transform();
	start_feet = _feet_of(start_xf);
	climb_out = 0.0f;
	climb_out_goal = 0.0f;
	climb_feet_now = start_feet;
	climb_feet_normal = flat(p_normal).normalized();
	time = 0.0;
	duration = 1.0;
	hold_time = 0.0;
	climb_requested = false;
	release_requested = false;
	jump_requested = false;
	active = true;
	global_stats.climbs.increment();
	emit_signal(SNAME("climb_started"));
	_step_climb(0.0); // the pose's targets from this frame
	return true;
}

// Each frame: the controller's wish moves the chest's point over the face (up and down, along it); a ray from in front
// of the new point back at the face finds it again (a curved face followed, its normal the new one), a face in the way
// along the move is gone onto (an inside corner), a face beyond an edge turned round to (an outside corner). Up to where
// the hands find no face: off over the top (a mantle) or hanging from it; down to the floor: standing.
void FellowTraversal3D::_step_climb(double p_delta) {
	CollisionObject3D *body = _get_body();
	if (!body || !body->is_inside_tree()) {
		_end_climb(false, Vector3());
		return;
	}
	hold_time += p_delta;
	Vector3 n = climb_normal;
	Vector3 nf = flat(n);
	if (nf.length() < 1e-3f) {
		_end_climb(false, Vector3());
		return;
	}
	nf.normalize();
	if (release_requested) {
		_end_climb(false, nf * 1.0f);
		return;
	}
	Vector3 t_up = UP - n * UP.dot(n);
	t_up.normalize();
	const Vector3 left = n.cross(t_up).normalized();
	// The wish: the climb input up or down, else the intent (towards the face: up), along the face by the intent. An
	// intent held turns with the face since it was set (round a tower or a corner it keeps going the same way).
	Vector3 fi = flat(intent);
	if (fi.length() > 0.3f) {
		if (!climb_hold || fi.normalized().dot(climb_hold_intent) < 0.95f) {
			climb_hold = true;
			climb_hold_intent = fi.normalized();
			climb_hold_normal = nf;
		}
		fi = fi.rotated(UP, climb_hold_normal.signed_angle_to(nf, UP));
	} else {
		climb_hold = false;
	}
	float up_in = climb_input;
	if (Math::abs(up_in) < 0.05f) {
		up_in = Math::abs(intent.y) > 0.05f ? intent.y : fi.dot(-nf);
	}
	const Vector3 left_flat = flat(left).normalized();
	Vector2 wish(fi.dot(left_flat), up_in);
	if (wish.length() > 1.0f) {
		wish.normalize();
	}
	if (hold_time < CLIMB_GRAB) {
		wish = Vector2();
	}
	HashSet<RID> exclude;
	exclude.insert(body->get_rid());
	if (jump_requested) {
		// A lunge the way the wish goes (up without one), as far as climb_jump_distance finds the face and room for
		// the body (sampled every 0.2 m: up to the last place it does).
		jump_requested = false;
		Vector3 dir = t_up * wish.y + left * wish.x;
		dir = dir.length() > 0.1f ? dir.normalized() : t_up;
		Vector3 best_point, best_normal;
		float best = 0.0f;
		for (float d = 0.2f; d <= climb_jump_distance + 1e-3f; d += 0.2f) {
			Vector3 jp, jn;
			ObjectID jc;
			const Vector3 at = climb_point + dir * d;
			if (!_probe_wall(at + n * 0.6f, -n, 1.2f, jp, jn, jc) || !_climbable(jn, jc) || !_capsule_free(_climb_feet(jp, jn) + UP * 0.02f, radius * 0.95f, height - 0.04f, exclude)) {
				break;
			}
			best = d;
			best_point = jp;
			best_normal = jn;
		}
		if (best >= 0.4f && hold_time >= CLIMB_GRAB) {
			lunge.active = true;
			lunge.t = 0.0;
			lunge.duration = 0.2 + 0.15 * best;
			lunge.from_point = climb_point;
			lunge.from_normal = n;
			lunge.to_point = best_point;
			lunge.to_normal = best_normal;
			emit_signal(SNAME("climb_jumped"), best);
		}
	}
	if (lunge.active) {
		// Out from the face a little and onto the place, the hands ahead; no other move meanwhile.
		lunge.t += p_delta;
		const float u = float(CLAMP(lunge.t / lunge.duration, 0.0, 1.0));
		const float e = smooth(u);
		climb_travel += lunge.from_point.lerp(lunge.to_point, e).distance_to(climb_point);
		climb_point = lunge.from_point.lerp(lunge.to_point, e);
		climb_normal = lunge.from_normal.slerp(lunge.to_normal, e).normalized();
		n = climb_normal;
		nf = flat(n).normalized();
		const Vector3 feet = _climb_feet(climb_point, n) + flat(n).normalized() * (0.12f * Math::sin(float(Math::PI) * u) + climb_out);
		climb_facing = -nf;
		_place(body, feet, climb_facing, p_delta);
		climb_feet_now = feet;
		climb_feet_normal = nf;
		if (u >= 1.0f) {
			lunge.active = false;
		}
		t_up = UP - n * UP.dot(n);
		t_up.normalize();
		const Vector3 l2 = n.cross(t_up).normalized();
		hints.active = true;
		hints.kind = KIND_CLIMB;
		hints.look_weight = 0.0f;
		hints.look_weight = 0.0f;
		hints.inward = -nf;
		hints.left = flat(l2).normalized();
		for (int s = 0; s < 2; s++) {
			const float side = s == 0 ? 1.0f : -1.0f;
			hints.hand[s] = lunge.to_point + t_up * (CLIMB_HANDS - CLIMB_CHEST + CLIMB_STEP * 0.5f) + l2 * (0.25f * side) + n * 0.04f;
			hints.hand_weight[s] = 1.0f;
			hints.foot[s] = climb_point + t_up * (CLIMB_FEET - CLIMB_CHEST) + l2 * (0.15f * side) + n * 0.08f;
			hints.foot_weight[s] = 1.0f - Math::sin(float(Math::PI) * u);
			hints.foot_follow[s] = 0.0f;
		}
		hints.lean = Math::asin(CLAMP(n.y, -1.0f, 1.0f));
		return;
	}
	// Down onto the floor: standing.
	if (wish.y < -0.1f) {
		Vector3 fp, fn;
		ObjectID fc;
		const Vector3 feet_now = _climb_feet(climb_point, n);
		if (_probe_wall(feet_now + UP * 0.3f, -UP, 0.45f, fp, fn, fc) && fn.y > Math::cos(Math::deg_to_rad(max_ledge_slope))) {
			_place(body, Vector3(feet_now.x, fp.y, feet_now.z), climb_facing, p_delta);
			_end_climb(false, Vector3());
			return;
		}
	}
	// The top: the hands' height finds no climbable face going up — over it, or hanging from it.
	if (wish.y > 0.1f) {
		Vector3 hp, hn;
		ObjectID hc;
		const Vector3 hands = climb_point + t_up * (hang_reach - CLIMB_CHEST);
		if (!_probe_wall(hands + n * 0.6f, -n, 1.2f, hp, hn, hc) || !_climbable(hn, hc)) {
			Ledge le;
			if (!_climb_top(le)) {
				le = _check(-nf, true, 0.0f);
			}
			last_check = le;
			if (le.kind == KIND_LOW || le.kind == KIND_HIGH) {
				_end_climb(true, Vector3());
				_start(le, 0.0f);
				return;
			}
			if (hang && le.inward != Vector3() && le.kind == KIND_BLOCKED && le.reason != "no room above" && _capsule_free(_hang_feet_at(le.edge, le.inward) + UP * 0.02f, radius * 0.95f, height - 0.04f, exclude)) {
				_end_climb(true, Vector3());
				_start_hang(le);
				return;
			}
			wish.y = 0.0f; // nothing to go onto: no higher
		}
	}
	const Vector3 move = (t_up * wish.y + left * wish.x) * (climb_speed * float(p_delta));
	if (move.length_squared() > 1e-10f) {
		const Vector3 md = move.normalized();
		const Vector3 to = climb_point + move;
		Vector3 hp, hn;
		ObjectID hc;
		bool hit = false;
		// A face in the way along the move (an inside corner, a ceiling). Milestone 150: an underside the hands can go
		// round (a string course's, a cornice's: the face going on up in front of it) is not in the way.
		const float floor_y = Math::cos(Math::deg_to_rad(max_ledge_slope));
		if (_probe_wall(climb_point + n * 0.05f, md, radius + 0.15f, hp, hn, hc) && hn.dot(n) < 0.9f && (_climbable(hn, hc) || hn.y > floor_y)) {
			hit = true;
		} else if (_probe_wall(to + n * 0.6f, -n, 1.2f, hp, hn, hc)) {
			hit = true; // the face, found again
		} else if (_probe_wall(to - n * 0.3f + md * 0.6f, -md, 1.0f, hp, hn, hc)) {
			hit = true; // past an edge: the face round it
		}
		if (hit && _climbable(hn, hc)) {
			// Milestone 150: where the capsule does not fit at its gap (a course standing out over or under the point,
			// a plinth the wall steps back from), it stands out from the face as far as it must.
			float out = _climb_clearance(hp, hn, exclude);
			if (out >= 0.0f) {
				// Out already for what is a step ahead (the capsule's top reaches a course before the chest does).
				const float ahead = out > 0.0f || climb_out_goal > 0.0f || !_capsule_free(_climb_feet(hp + md * CLIMB_OUT_AHEAD, hn) + UP * 0.02f, radius * 0.95f, height - 0.04f, exclude) ? _climb_clearance(hp + md * CLIMB_OUT_AHEAD, hn, exclude) : 0.0f;
				climb_travel += hp.distance_to(climb_point);
				climb_point = hp;
				climb_normal = hn;
				climb_out_goal = MAX(out, ahead);
			}
		} else if (hit && hn.y > floor_y && wish.y > 0.1f) {
			// The face gives onto ground to walk on: off the wall onto it.
			_end_climb(true, t_up * climb_speed);
			return;
		}
	}
	n = climb_normal;
	nf = flat(n).normalized();
	// The facing turns towards the face's over about a tenth of a second (round a corner).
	const float turn = p_delta > 0.0 ? 1.0f - Math::exp(-float(p_delta) * 12.0f) : 1.0f;
	climb_facing = climb_facing.lerp(-nf, turn);
	climb_facing = flat(climb_facing).length() > 1e-3f ? flat(climb_facing).normalized() : -nf;
	const float w = smooth(float(hold_time / CLIMB_GRAB));
	// Milestone 150: standing out from the face no farther than the capsule must there (eased back in as it can), the
	// feet's distance from the face eased (onto a course's front and off it again).
	if (p_delta > 0.0 && move.length_squared() <= 1e-10f) {
		const float out_now = _climb_clearance(climb_point, n, exclude);
		if (out_now >= 0.0f) {
			climb_out_goal = out_now;
		}
	}
	climb_out = climb_out_goal > climb_out ? MIN(climb_out_goal, climb_out + float(p_delta) * CLIMB_OUT_RATE) : MAX(climb_out_goal, climb_out - float(p_delta) * CLIMB_IN_RATE);
	const Vector3 goal = start_feet.lerp(_climb_feet(climb_point, n) + nf * climb_out, w);
	Vector3 feet = goal;
	if (w >= 1.0f && p_delta > 0.0 && nf.dot(climb_feet_normal) > 0.999f) {
		// Back in towards the face slowly; out from it at once (never into what stands out of it). Not round a
		// corner or a curve (the face's normal turning): there the feet follow it as before.
		const Vector3 dv = goal - climb_feet_now;
		const float dn = dv.dot(nf);
		feet = climb_feet_now + (dv - nf * dn) + nf * MAX(dn, -float(p_delta) * CLIMB_IN_RATE);
	}
	climb_feet_now = feet;
	climb_feet_normal = nf;
	_place(body, feet, climb_facing, p_delta);
	// The pose: the hands over the head and the feet on the face, a step apart, changing over as it climbs.
	t_up = UP - n * UP.dot(n);
	t_up.normalize();
	const Vector3 l2 = n.cross(t_up).normalized();
	const int phase = int(Math::floor(climb_travel / CLIMB_STEP));
	hints.active = true;
	hints.kind = KIND_CLIMB;
	hints.look_weight = 0.0f;
	hints.progress = 0.0f;
	hints.inward = -nf;
	hints.left = flat(l2).normalized();
	for (int s = 0; s < 2; s++) {
		const float lead = ((phase + s) % 2 == 0) ? CLIMB_STEP : 0.0f;
		const float side = s == 0 ? 1.0f : -1.0f;
		hints.hand[s] = climb_point + t_up * (CLIMB_HANDS - CLIMB_CHEST + lead) + l2 * (0.25f * side) + n * 0.04f;
		hints.hand_weight[s] = w;
		hints.foot[s] = climb_point + t_up * (CLIMB_FEET - CLIMB_CHEST + lead) + l2 * (0.15f * side) + n * 0.08f;
		hints.foot_weight[s] = w;
		hints.foot_follow[s] = 0.0f;
	}
	hints.lean = Math::asin(CLAMP(n.y, -1.0f, 1.0f)); // a slab's face: the torso towards it
	hints.hips_drop = 0.0f;
	hints.body_offset = Vector3();
	hints.clip.unref();
}

void FellowTraversal3D::_end_climb(bool p_at_top, const Vector3 &p_velocity) {
	active = false;
	hints.active = false;
	hints.hand_weight[0] = hints.hand_weight[1] = 0.0f;
	hints.hand_grip[0] = hints.hand_grip[1] = 0.0f;
	hints.look_weight = 0.0f;
	hints.foot_weight[0] = hints.foot_weight[1] = 0.0f;
	hints.lean = 0.0f;
	release_requested = false;
	cooldown = p_at_top ? 0.0 : 0.5;
	if (CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(_get_body())) {
		cb->set_velocity(p_velocity);
	}
	emit_signal(SNAME("climb_finished"), p_at_top);
}

bool FellowTraversal3D::try_climb(const Vector3 &p_direction) {
	if (active || !enabled) {
		return false;
	}
	CollisionObject3D *body = _get_body();
	if (!body) {
		return false;
	}
	_read_body_shape(body);
	Vector3 point, normal;
	const Vector3 d = flat(p_direction).length() > 0.1f ? p_direction : (flat(intent).length() > 0.1f ? intent : -body->get_global_transform().basis.get_column(2));
	return _find_climb(d, point, normal) && _start_climb(point, normal);
}

Node3D *FellowTraversal3D::get_ladder() const {
	return active && action == KIND_LADDER ? ObjectDB::get_instance<FellowLadder3D>(ladder_id) : nullptr;
}

Dictionary FellowTraversal3D::find_ledge(const Vector3 &p_direction) {
	CollisionObject3D *body = _get_body();
	Vector3 d = p_direction;
	bool air = false;
	float speed = 0.0f;
	if (const CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(body)) {
		if (d == Vector3()) {
			d = flat(intent).length() > 0.1f ? intent : cb->get_velocity();
		}
		air = !cb->is_on_floor();
		speed = flat(cb->get_velocity()).length();
	}
	last_check = _check(d, air && grab_in_air, speed);
	return _ledge_dict(last_check);
}

bool FellowTraversal3D::try_mantle(const Vector3 &p_direction) {
	if (active || !enabled) {
		return false;
	}
	CollisionObject3D *body = _get_body();
	Vector3 d = p_direction;
	bool air = false;
	float speed = 0.0f;
	if (const CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(body)) {
		if (d == Vector3()) {
			d = flat(intent).length() > 0.1f ? intent : cb->get_velocity();
		}
		air = !cb->is_on_floor();
		speed = flat(cb->get_velocity()).length();
	}
	if (air && !grab_in_air) {
		return false;
	}
	last_check = _check(d, air, speed);
	return _start(last_check, speed);
}

Dictionary FellowTraversal3D::get_pose_targets() const {
	Dictionary d;
	d["active"] = hints.active;
	d["kind"] = int(hints.kind);
	d["progress"] = hints.progress;
	d["inward"] = hints.inward;
	d["hand_left"] = hints.hand[0];
	d["hand_right"] = hints.hand[1];
	d["hand_weights"] = Vector2(hints.hand_weight[0], hints.hand_weight[1]);
	d["hand_grips"] = Vector2(hints.hand_grip[0], hints.hand_grip[1]);
	d["hand_reach"] = Vector2(hints.hand_reach[0], hints.hand_reach[1]);
	d["hold_normal_left"] = hints.hold_normal[0];
	d["hold_normal_right"] = hints.hold_normal[1];
	d["hold_left"] = hints.hold[0];
	d["hold_right"] = hints.hold[1];
	d["hold_lip_left"] = hints.hold_lip[0];
	d["hold_lip_right"] = hints.hold_lip[1];
	d["look"] = hints.look;
	d["look_weight"] = hints.look_weight;
	d["foot_left"] = hints.foot[0];
	d["foot_right"] = hints.foot[1];
	d["foot_weights"] = Vector2(hints.foot_weight[0], hints.foot_weight[1]);
	d["lean"] = hints.lean;
	d["hips_drop"] = hints.hips_drop;
	d["body_offset"] = hints.body_offset;
	d["foot_follow"] = Vector2(hints.foot_follow[0], hints.foot_follow[1]);
	d["clip"] = hints.clip;
	d["clip_time"] = hints.clip_time;
	return d;
}

Dictionary FellowTraversal3D::_ledge_dict(const Ledge &p_ledge) {
	Dictionary d;
	d["kind"] = int(p_ledge.kind);
	d["reason"] = p_ledge.reason;
	d["edge"] = p_ledge.edge;
	d["inward"] = p_ledge.inward;
	d["top_normal"] = p_ledge.top_normal;
	d["height"] = p_ledge.height;
	d["target"] = p_ledge.target;
	d["depth"] = p_ledge.depth;
	d["open_below"] = p_ledge.open_below;
	d["spread"] = p_ledge.spread; // milestone 152
	d["collider"] = ObjectDB::get_instance(p_ledge.collider);
	return d;
}

void FellowTraversal3D::_draw_debug() {
	if (!debug_draw || !is_inside_tree()) {
		return;
	}
	if (!debug_instance) {
		debug_mesh.instantiate();
		debug_material.instantiate();
		debug_material->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
		debug_material->set_flag(BaseMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
		debug_material->set_flag(BaseMaterial3D::FLAG_DISABLE_DEPTH_TEST, true);
		debug_instance = memnew(MeshInstance3D);
		debug_instance->set_as_top_level(true);
		debug_instance->set_mesh(debug_mesh);
		debug_instance->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
		add_child(debug_instance, false, INTERNAL_MODE_BACK);
		debug_instance->set_global_transform(Transform3D());
	}
	debug_mesh->clear_surfaces();
	const Ledge &l = active ? ledge : last_check;
	if (l.kind == KIND_NONE) {
		return;
	}
	const bool ok = l.kind == KIND_LOW || l.kind == KIND_HIGH || l.kind == KIND_VAULT;
	const Color c = ok ? Color(0.2f, 1.0f, 0.3f) : Color(1.0f, 0.25f, 0.2f);
	debug_mesh->surface_begin(Mesh::PRIMITIVE_LINES, debug_material);
	auto line = [&](const Vector3 &a, const Vector3 &b, const Color &col) {
		debug_mesh->surface_set_color(col);
		debug_mesh->surface_add_vertex(a);
		debug_mesh->surface_set_color(col);
		debug_mesh->surface_add_vertex(b);
	};
	const Vector3 left = UP.cross(l.inward).normalized();
	line(l.edge - left * 0.4f, l.edge + left * 0.4f, c);
	line(l.edge, l.edge + l.inward * 0.3f, c);
	// The capsule's footprint where the body goes.
	for (int i = 0; i < 16; i++) {
		const float a0 = Math::TAU * i / 16.0f;
		const float a1 = Math::TAU * (i + 1) / 16.0f;
		const Vector3 o = l.target + UP * 0.02f;
		line(o + Vector3(Math::cos(a0), 0, Math::sin(a0)) * radius, o + Vector3(Math::cos(a1), 0, Math::sin(a1)) * radius, c);
		line(o + UP * height + Vector3(Math::cos(a0), 0, Math::sin(a0)) * radius, o + UP * height + Vector3(Math::cos(a1), 0, Math::sin(a1)) * radius, c);
	}
	if (active) {
		Vector3 prev = _path(0.0, ledge.edge, ledge.inward, ledge.target);
		for (int i = 1; i <= 16; i++) {
			const Vector3 p = _path(i / 16.0, ledge.edge, ledge.inward, ledge.target);
			line(prev, p, Color(1.0f, 0.85f, 0.2f));
			prev = p;
		}
	}
	debug_mesh->surface_end();
}

void FellowTraversal3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			set_physics_process_internal(!Engine::get_singleton()->is_editor_hint());
			skip_checks = int(uint64_t(get_instance_id()) % uint64_t(check_interval));
		} break;
		case NOTIFICATION_EXIT_TREE: {
			if (active) {
				cancel();
			}
			has_last_origin = false;
		} break;
		case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
			const double dt = get_physics_process_delta_time();
			CollisionObject3D *body = _get_body();
			if (!body) {
				break;
			}
			if (active) {
				aim.active = false;
				hints.air_reach = false;
				hints.foot_clear = false;
				_step(dt);
				has_last_origin = false;
			} else {
				cooldown -= dt;
				const Vector3 v = _body_velocity(body, dt);
				if (aim.active) {
					// Milestone 201 (decision 0343): a jump aimed at a hold, caught at its top.
					_step_aim(dt);
				}
				if (!active && !aim.active && enabled && ladders && cooldown <= 0.0 && !FellowLadder3D::get_all().is_empty()) {
					// Milestone 75: a ladder in reach, going towards it.
					const CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(body);
					const Vector3 d = flat(intent).length() > 0.1f ? intent : v;
					if (flat(d).length() > 0.1f) {
						_read_body_shape(body);
						float h = 0.0f;
						bool from_top = false;
						if (FellowLadder3D *l = _find_ladder(_feet_of(body->get_global_transform()), d, cb && !cb->is_on_floor(), h, from_top)) {
							_start_ladder(l, h, from_top);
						}
					}
				}
				if (!active && enabled && hang && drop_to_hang && cooldown <= 0.0) {
					// Milestone 84: walking slowly over an edge, hanging from it.
					const CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(body);
					if (cb && cb->is_on_floor() && flat(intent).length() > 0.5f && flat(v).length() <= drop_max_speed) {
						_read_body_shape(body);
						Ledge l;
						Vector3 mid;
						if (_find_drop(intent, l, mid)) {
							_start_drop(l, mid);
						}
					}
				}
				if (!active && !aim.active && enabled && auto_mantle && cooldown <= 0.0) {
					const CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(body);
					const bool air = cb && !cb->is_on_floor();
					const float speed = flat(v).length();
					// The player's intent when the controller gives it (a body pressed against a wall has lost its
					// velocity into it to the slide), else the body's velocity.
					const bool wants = flat(intent).length() > 0.1f;
					if ((wants || speed >= auto_min_speed) && (!air || (grab_in_air && v.y < 1.0f))) {
						// Nothing in reach last time: the next check check_interval frames later (staggered by
						// node); a wall in reach: every frame.
						if (skip_checks > 0) {
							skip_checks--;
						} else {
							last_check = _check(wants ? intent : v, air, speed);
							if (last_check.kind == KIND_NONE) {
								skip_checks = check_interval - 1;
							}
							// Milestone 75: in the air, a ledge it cannot climb (no room on its top), or any with
							// hang_first, is hung from when its edge is about the hands' reach above the feet.
							const float over = last_check.edge.y - _feet_of(body->get_global_transform()).y;
							const bool climbable = last_check.kind == KIND_LOW || last_check.kind == KIND_HIGH;
							const bool hangable = air && hang && last_check.inward != Vector3() && over > hang_reach - 0.8f && over < hang_reach + 0.4f && ((last_check.kind == KIND_BLOCKED && (last_check.reason != "no room above" || _hands_room(last_check, 0.2f))) || (hang_first && climbable));
							if (hangable && _start_hang(last_check)) {
								// hanging
							} else if (!(air && last_check.kind == KIND_VAULT) && !(last_check.open_below && !air) && !_vault_early(last_check, v)) {
								_start(last_check, speed);
							}
						}
					}
				}
				if (!active && !aim.active && enabled && free_climb && cooldown <= 0.0) {
					// Milestone 148 (decision 0276): pushing at a climbable face with nothing to mantle onto, or caught
					// against it in the air: climbing it.
					const CharacterBody3D *cb = Object::cast_to<CharacterBody3D>(body);
					const bool air = cb && !cb->is_on_floor();
					if (flat(intent).length() > 0.5f && (!air || (grab_in_air && v.y < 1.0f))) {
						_read_body_shape(body);
						Vector3 point, normal;
						if (_find_climb(intent, point, normal)) {
							_start_climb(point, normal);
						}
					}
				}
			}
			_draw_debug();
		} break;
	}
}

PackedStringArray FellowTraversal3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	if (!is_inside_tree()) {
		return warnings;
	}
	const CollisionObject3D *body = _get_body();
	if (!body) {
		if (body_path.is_empty()) {
			warnings.push_back(RTR("A FellowTraversal3D moves the body it is a child of: put it under a CharacterBody3D (or set Body Path)."));
		} else {
			warnings.push_back(vformat(RTR("Body Path (%s) leads to no CollisionObject3D."), String(body_path)));
		}
	} else {
		bool shape = false;
		for (int i = 0; i < body->get_child_count(); i++) {
			const CollisionShape3D *cs = Object::cast_to<CollisionShape3D>(body->get_child(i));
			shape = shape || (cs && cs->get_shape().is_valid());
		}
		if (!shape) {
			warnings.push_back(RTR("The body has no CollisionShape3D child: its capsule (the room it needs on a ledge) is taken as 0.35 m by 1.8 m."));
		}
	}
	if (!(min_height < low_max_height && low_max_height <= max_height)) {
		warnings.push_back(RTR("The heights must grow: Min Height < Low Max Height <= Max Height."));
	}
	return warnings;
}

void FellowTraversal3D::set_body_path(const NodePath &p_path) {
	body_path = p_path;
	has_last_origin = false;
	update_configuration_warnings();
}

void FellowTraversal3D::set_enabled(bool p_enabled) {
	enabled = p_enabled;
	if (!enabled && active) {
		_finish(true);
	}
}

void FellowTraversal3D::set_min_height(float p_height) {
	min_height = MAX(0.0f, p_height);
	update_configuration_warnings();
	update_gizmos();
}

void FellowTraversal3D::set_low_max_height(float p_height) {
	low_max_height = MAX(0.0f, p_height);
	update_configuration_warnings();
	update_gizmos();
}

void FellowTraversal3D::set_max_height(float p_height) {
	max_height = MAX(0.0f, p_height);
	update_configuration_warnings();
	update_gizmos();
}

void FellowTraversal3D::set_reach_distance(float p_distance) {
	reach_distance = MAX(0.0f, p_distance);
	update_gizmos();
}

void FellowTraversal3D::set_debug_draw(bool p_enabled) {
	debug_draw = p_enabled;
	if (!debug_draw && debug_instance) {
		debug_instance->queue_free();
		debug_instance = nullptr;
		debug_mesh.unref();
	}
}

void FellowTraversal3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("find_ledge", "direction"), &FellowTraversal3D::find_ledge, DEFVAL(Vector3()));
	ClassDB::bind_method(D_METHOD("try_mantle", "direction"), &FellowTraversal3D::try_mantle, DEFVAL(Vector3()));
	ClassDB::bind_method(D_METHOD("cancel"), &FellowTraversal3D::cancel);
	ClassDB::bind_method(D_METHOD("is_active"), &FellowTraversal3D::is_active);
	ClassDB::bind_method(D_METHOD("get_action"), &FellowTraversal3D::get_action);
	ClassDB::bind_method(D_METHOD("get_progress"), &FellowTraversal3D::get_progress);
	ClassDB::bind_method(D_METHOD("get_last_check"), &FellowTraversal3D::get_last_check);
	ClassDB::bind_method(D_METHOD("get_pose_targets"), &FellowTraversal3D::get_pose_targets);
	ClassDB::bind_static_method("FellowTraversal3D", D_METHOD("get_global_stats"), &FellowTraversal3D::get_global_stats);
	ClassDB::bind_static_method("FellowTraversal3D", D_METHOD("reset_global_stats"), &FellowTraversal3D::reset_global_stats);
	ClassDB::bind_method(D_METHOD("set_intent", "direction"), &FellowTraversal3D::set_intent);
	ClassDB::bind_method(D_METHOD("get_intent"), &FellowTraversal3D::get_intent);

	ClassDB::bind_method(D_METHOD("set_body_path", "path"), &FellowTraversal3D::set_body_path);
	ClassDB::bind_method(D_METHOD("get_body_path"), &FellowTraversal3D::get_body_path);
	ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &FellowTraversal3D::set_enabled);
	ClassDB::bind_method(D_METHOD("is_enabled"), &FellowTraversal3D::is_enabled);
	ClassDB::bind_method(D_METHOD("set_auto_mantle", "enabled"), &FellowTraversal3D::set_auto_mantle);
	ClassDB::bind_method(D_METHOD("is_auto_mantle"), &FellowTraversal3D::is_auto_mantle);
	ClassDB::bind_method(D_METHOD("set_auto_min_speed", "speed"), &FellowTraversal3D::set_auto_min_speed);
	ClassDB::bind_method(D_METHOD("get_auto_min_speed"), &FellowTraversal3D::get_auto_min_speed);
	ClassDB::bind_method(D_METHOD("set_grab_in_air", "enabled"), &FellowTraversal3D::set_grab_in_air);
	ClassDB::bind_method(D_METHOD("is_grab_in_air"), &FellowTraversal3D::is_grab_in_air);
	ClassDB::bind_method(D_METHOD("set_vault", "enabled"), &FellowTraversal3D::set_vault);
	ClassDB::bind_method(D_METHOD("is_vault"), &FellowTraversal3D::is_vault);
	ClassDB::bind_method(D_METHOD("set_align_to_wall", "enabled"), &FellowTraversal3D::set_align_to_wall);
	ClassDB::bind_method(D_METHOD("is_align_to_wall"), &FellowTraversal3D::is_align_to_wall);
	ClassDB::bind_method(D_METHOD("set_min_height", "height"), &FellowTraversal3D::set_min_height);
	ClassDB::bind_method(D_METHOD("get_min_height"), &FellowTraversal3D::get_min_height);
	ClassDB::bind_method(D_METHOD("set_low_max_height", "height"), &FellowTraversal3D::set_low_max_height);
	ClassDB::bind_method(D_METHOD("get_low_max_height"), &FellowTraversal3D::get_low_max_height);
	ClassDB::bind_method(D_METHOD("set_max_height", "height"), &FellowTraversal3D::set_max_height);
	ClassDB::bind_method(D_METHOD("get_max_height"), &FellowTraversal3D::get_max_height);
	ClassDB::bind_method(D_METHOD("set_vault_max_height", "height"), &FellowTraversal3D::set_vault_max_height);
	ClassDB::bind_method(D_METHOD("get_vault_max_height"), &FellowTraversal3D::get_vault_max_height);
	ClassDB::bind_method(D_METHOD("set_vault_max_depth", "depth"), &FellowTraversal3D::set_vault_max_depth);
	ClassDB::bind_method(D_METHOD("get_vault_max_depth"), &FellowTraversal3D::get_vault_max_depth);
	ClassDB::bind_method(D_METHOD("set_vault_min_speed", "speed"), &FellowTraversal3D::set_vault_min_speed);
	ClassDB::bind_method(D_METHOD("get_vault_min_speed"), &FellowTraversal3D::get_vault_min_speed);
	ClassDB::bind_method(D_METHOD("set_reach_distance", "distance"), &FellowTraversal3D::set_reach_distance);
	ClassDB::bind_method(D_METHOD("get_reach_distance"), &FellowTraversal3D::get_reach_distance);
	ClassDB::bind_method(D_METHOD("set_check_interval", "frames"), &FellowTraversal3D::set_check_interval);
	ClassDB::bind_method(D_METHOD("get_check_interval"), &FellowTraversal3D::get_check_interval);
	ClassDB::bind_method(D_METHOD("set_max_wall_angle", "degrees"), &FellowTraversal3D::set_max_wall_angle);
	ClassDB::bind_method(D_METHOD("get_max_wall_angle"), &FellowTraversal3D::get_max_wall_angle);
	ClassDB::bind_method(D_METHOD("set_max_ledge_slope", "degrees"), &FellowTraversal3D::set_max_ledge_slope);
	ClassDB::bind_method(D_METHOD("get_max_ledge_slope"), &FellowTraversal3D::get_max_ledge_slope);
	ClassDB::bind_method(D_METHOD("set_collision_mask", "mask"), &FellowTraversal3D::set_collision_mask);
	ClassDB::bind_method(D_METHOD("get_collision_mask"), &FellowTraversal3D::get_collision_mask);
	ClassDB::bind_method(D_METHOD("set_low_duration", "seconds"), &FellowTraversal3D::set_low_duration);
	ClassDB::bind_method(D_METHOD("get_low_duration"), &FellowTraversal3D::get_low_duration);
	ClassDB::bind_method(D_METHOD("set_high_duration", "seconds"), &FellowTraversal3D::set_high_duration);
	ClassDB::bind_method(D_METHOD("get_high_duration"), &FellowTraversal3D::get_high_duration);
	ClassDB::bind_method(D_METHOD("set_vault_duration", "seconds"), &FellowTraversal3D::set_vault_duration);
	ClassDB::bind_method(D_METHOD("get_vault_duration"), &FellowTraversal3D::get_vault_duration);
	ClassDB::bind_method(D_METHOD("set_exit_speed", "speed"), &FellowTraversal3D::set_exit_speed);
	ClassDB::bind_method(D_METHOD("get_exit_speed"), &FellowTraversal3D::get_exit_speed);
	ClassDB::bind_method(D_METHOD("set_low_clip", "clip"), &FellowTraversal3D::set_low_clip);
	ClassDB::bind_method(D_METHOD("get_low_clip"), &FellowTraversal3D::get_low_clip);
	ClassDB::bind_method(D_METHOD("set_high_clip", "clip"), &FellowTraversal3D::set_high_clip);
	ClassDB::bind_method(D_METHOD("get_high_clip"), &FellowTraversal3D::get_high_clip);
	ClassDB::bind_method(D_METHOD("set_vault_clip", "clip"), &FellowTraversal3D::set_vault_clip);
	ClassDB::bind_method(D_METHOD("get_vault_clip"), &FellowTraversal3D::get_vault_clip);
	ClassDB::bind_method(D_METHOD("set_leap_timing", "kind", "time", "reach", "progress", "lift", "hands"), &FellowTraversal3D::set_leap_timing);
	ClassDB::bind_method(D_METHOD("clear_leap_timing", "kind"), &FellowTraversal3D::clear_leap_timing);
	ClassDB::bind_method(D_METHOD("has_leap_timing", "kind"), &FellowTraversal3D::has_leap_timing);
	ClassDB::bind_method(D_METHOD("set_leap_gravity", "gravity"), &FellowTraversal3D::set_leap_gravity);
	ClassDB::bind_method(D_METHOD("get_leap_gravity"), &FellowTraversal3D::get_leap_gravity);
	ClassDB::bind_method(D_METHOD("set_leap_push_force", "body_weights"), &FellowTraversal3D::set_leap_push_force);
	ClassDB::bind_method(D_METHOD("get_leap_push_force"), &FellowTraversal3D::get_leap_push_force);
	ClassDB::bind_method(D_METHOD("set_climb_pull_speed", "speed"), &FellowTraversal3D::set_climb_pull_speed);
	ClassDB::bind_method(D_METHOD("get_climb_pull_speed"), &FellowTraversal3D::get_climb_pull_speed);
	ClassDB::bind_method(D_METHOD("set_hang_step_up_height", "height"), &FellowTraversal3D::set_hang_step_up_height);
	ClassDB::bind_method(D_METHOD("set_hang_side_dead_zone", "zone"), &FellowTraversal3D::set_hang_side_dead_zone);
	ClassDB::bind_method(D_METHOD("get_hang_side_dead_zone"), &FellowTraversal3D::get_hang_side_dead_zone);
	ClassDB::bind_method(D_METHOD("get_hang_step_up_height"), &FellowTraversal3D::get_hang_step_up_height);
	ClassDB::bind_method(D_METHOD("get_leap_phases"), &FellowTraversal3D::get_leap_phases);
	ClassDB::bind_method(D_METHOD("set_hang_clip", "clip"), &FellowTraversal3D::set_hang_clip);
	ClassDB::bind_method(D_METHOD("get_hang_clip"), &FellowTraversal3D::get_hang_clip);
	ClassDB::bind_method(D_METHOD("set_clip_root_bone", "bone"), &FellowTraversal3D::set_clip_root_bone);
	ClassDB::bind_method(D_METHOD("get_clip_root_bone"), &FellowTraversal3D::get_clip_root_bone);
	ClassDB::bind_method(D_METHOD("set_debug_draw", "enabled"), &FellowTraversal3D::set_debug_draw);
	ClassDB::bind_method(D_METHOD("is_debug_draw"), &FellowTraversal3D::is_debug_draw);
	ClassDB::bind_method(D_METHOD("try_hang", "direction"), &FellowTraversal3D::try_hang, DEFVAL(Vector3()));
	ClassDB::bind_method(D_METHOD("aim_jump_at_hold", "direction", "gravity", "max_speed"), &FellowTraversal3D::aim_jump_at_hold, DEFVAL(0.0f));
	ClassDB::bind_method(D_METHOD("is_aiming"), &FellowTraversal3D::is_aiming);
	ClassDB::bind_method(D_METHOD("get_aim_state"), &FellowTraversal3D::get_aim_state);
	ClassDB::bind_method(D_METHOD("try_ladder"), &FellowTraversal3D::try_ladder);
	ClassDB::bind_method(D_METHOD("climb_up"), &FellowTraversal3D::climb_up);
	ClassDB::bind_method(D_METHOD("release"), &FellowTraversal3D::release);
	ClassDB::bind_method(D_METHOD("is_hanging"), &FellowTraversal3D::is_hanging);
	ClassDB::bind_method(D_METHOD("is_on_ladder"), &FellowTraversal3D::is_on_ladder);
	ClassDB::bind_method(D_METHOD("try_climb", "direction"), &FellowTraversal3D::try_climb, DEFVAL(Vector3()));
	ClassDB::bind_method(D_METHOD("is_climbing"), &FellowTraversal3D::is_climbing);
	ClassDB::bind_method(D_METHOD("get_ladder"), &FellowTraversal3D::get_ladder);
	ClassDB::bind_method(D_METHOD("set_climb_input", "input"), &FellowTraversal3D::set_climb_input);
	ClassDB::bind_method(D_METHOD("get_climb_input"), &FellowTraversal3D::get_climb_input);
	ClassDB::bind_method(D_METHOD("set_hang", "enabled"), &FellowTraversal3D::set_hang);
	ClassDB::bind_method(D_METHOD("is_hang"), &FellowTraversal3D::is_hang);
	ClassDB::bind_method(D_METHOD("set_hang_first", "enabled"), &FellowTraversal3D::set_hang_first);
	ClassDB::bind_method(D_METHOD("is_hang_first"), &FellowTraversal3D::is_hang_first);
	ClassDB::bind_method(D_METHOD("set_hang_reach", "reach"), &FellowTraversal3D::set_hang_reach);
	ClassDB::bind_method(D_METHOD("get_hang_reach"), &FellowTraversal3D::get_hang_reach);
	ClassDB::bind_method(D_METHOD("set_shimmy_speed", "speed"), &FellowTraversal3D::set_shimmy_speed);
	ClassDB::bind_method(D_METHOD("get_shimmy_speed"), &FellowTraversal3D::get_shimmy_speed);
	ClassDB::bind_method(D_METHOD("set_wrap_corners", "enabled"), &FellowTraversal3D::set_wrap_corners);
	ClassDB::bind_method(D_METHOD("is_wrap_corners"), &FellowTraversal3D::is_wrap_corners);
	ClassDB::bind_method(D_METHOD("set_hang_jump_distance", "distance"), &FellowTraversal3D::set_hang_jump_distance);
	ClassDB::bind_method(D_METHOD("get_hang_jump_distance"), &FellowTraversal3D::get_hang_jump_distance);
	ClassDB::bind_method(D_METHOD("set_hang_jump_height", "height"), &FellowTraversal3D::set_hang_jump_height);
	ClassDB::bind_method(D_METHOD("get_hang_jump_height"), &FellowTraversal3D::get_hang_jump_height);
	ClassDB::bind_method(D_METHOD("set_hang_jump_depth", "depth"), &FellowTraversal3D::set_hang_jump_depth);
	ClassDB::bind_method(D_METHOD("get_hang_jump_depth"), &FellowTraversal3D::get_hang_jump_depth);
	ClassDB::bind_method(D_METHOD("set_hang_reach_up", "height"), &FellowTraversal3D::set_hang_reach_up);
	ClassDB::bind_method(D_METHOD("get_hang_reach_up"), &FellowTraversal3D::get_hang_reach_up);
	ClassDB::bind_method(D_METHOD("set_hang_leap_windup", "seconds"), &FellowTraversal3D::set_hang_leap_windup);
	ClassDB::bind_method(D_METHOD("get_hang_leap_windup"), &FellowTraversal3D::get_hang_leap_windup);
	ClassDB::bind_method(D_METHOD("set_hang_brace_height", "height"), &FellowTraversal3D::set_hang_brace_height);
	ClassDB::bind_method(D_METHOD("get_hang_brace_height"), &FellowTraversal3D::get_hang_brace_height);
	ClassDB::bind_method(D_METHOD("set_hang_reach_side", "gap"), &FellowTraversal3D::set_hang_reach_side);
	ClassDB::bind_method(D_METHOD("get_hang_reach_side"), &FellowTraversal3D::get_hang_reach_side);
	ClassDB::bind_method(D_METHOD("set_hold_min_width", "width"), &FellowTraversal3D::set_hold_min_width);
	ClassDB::bind_method(D_METHOD("get_hold_min_width"), &FellowTraversal3D::get_hold_min_width);
	ClassDB::bind_method(D_METHOD("set_drop_to_hang", "enabled"), &FellowTraversal3D::set_drop_to_hang);
	ClassDB::bind_method(D_METHOD("is_drop_to_hang"), &FellowTraversal3D::is_drop_to_hang);
	ClassDB::bind_method(D_METHOD("set_drop_max_speed", "speed"), &FellowTraversal3D::set_drop_max_speed);
	ClassDB::bind_method(D_METHOD("get_drop_max_speed"), &FellowTraversal3D::get_drop_max_speed);
	ClassDB::bind_method(D_METHOD("try_drop", "direction"), &FellowTraversal3D::try_drop, DEFVAL(Vector3()));
	ClassDB::bind_method(D_METHOD("hang_jump"), &FellowTraversal3D::hang_jump);
	ClassDB::bind_method(D_METHOD("is_transferring"), &FellowTraversal3D::is_transferring);
	ClassDB::bind_method(D_METHOD("set_ladders", "enabled"), &FellowTraversal3D::set_ladders);
	ClassDB::bind_method(D_METHOD("is_ladders"), &FellowTraversal3D::is_ladders);
	ClassDB::bind_method(D_METHOD("set_ladder_speed", "speed"), &FellowTraversal3D::set_ladder_speed);
	ClassDB::bind_method(D_METHOD("get_ladder_speed"), &FellowTraversal3D::get_ladder_speed);
	ClassDB::bind_method(D_METHOD("set_ladder_reach", "reach"), &FellowTraversal3D::set_ladder_reach);
	ClassDB::bind_method(D_METHOD("get_ladder_reach"), &FellowTraversal3D::get_ladder_reach);
	ClassDB::bind_method(D_METHOD("set_free_climb", "enabled"), &FellowTraversal3D::set_free_climb);
	ClassDB::bind_method(D_METHOD("is_free_climb"), &FellowTraversal3D::is_free_climb);
	ClassDB::bind_method(D_METHOD("set_climb_mask", "mask"), &FellowTraversal3D::set_climb_mask);
	ClassDB::bind_method(D_METHOD("get_climb_mask"), &FellowTraversal3D::get_climb_mask);
	ClassDB::bind_method(D_METHOD("set_climb_speed", "speed"), &FellowTraversal3D::set_climb_speed);
	ClassDB::bind_method(D_METHOD("get_climb_speed"), &FellowTraversal3D::get_climb_speed);
	ClassDB::bind_method(D_METHOD("set_climb_max_overhang", "degrees"), &FellowTraversal3D::set_climb_max_overhang);
	ClassDB::bind_method(D_METHOD("get_climb_max_overhang"), &FellowTraversal3D::get_climb_max_overhang);
	ClassDB::bind_method(D_METHOD("set_climb_jump_distance", "distance"), &FellowTraversal3D::set_climb_jump_distance);
	ClassDB::bind_method(D_METHOD("get_climb_jump_distance"), &FellowTraversal3D::get_climb_jump_distance);

	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "body_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "CollisionObject3D"), "set_body_path", "get_body_path");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_mantle"), "set_auto_mantle", "is_auto_mantle");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "auto_min_speed", PROPERTY_HINT_RANGE, "0,10,0.01,or_greater,suffix:m/s"), "set_auto_min_speed", "get_auto_min_speed");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "grab_in_air"), "set_grab_in_air", "is_grab_in_air");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "align_to_wall"), "set_align_to_wall", "is_align_to_wall");
	ADD_GROUP("Heights", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_height", PROPERTY_HINT_RANGE, "0,3,0.01,or_greater,suffix:m"), "set_min_height", "get_min_height");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "low_max_height", PROPERTY_HINT_RANGE, "0,3,0.01,or_greater,suffix:m"), "set_low_max_height", "get_low_max_height");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_height", PROPERTY_HINT_RANGE, "0,4,0.01,or_greater,suffix:m"), "set_max_height", "get_max_height");
	ADD_GROUP("Detection", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "reach_distance", PROPERTY_HINT_RANGE, "0,2,0.01,or_greater,suffix:m"), "set_reach_distance", "get_reach_distance");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_wall_angle", PROPERTY_HINT_RANGE, "0,89,0.1,degrees"), "set_max_wall_angle", "get_max_wall_angle");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_ledge_slope", PROPERTY_HINT_RANGE, "0,89,0.1,degrees"), "set_max_ledge_slope", "get_max_ledge_slope");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "collision_mask", PROPERTY_HINT_LAYERS_3D_PHYSICS), "set_collision_mask", "get_collision_mask");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "check_interval", PROPERTY_HINT_RANGE, "1,8,1"), "set_check_interval", "get_check_interval");
	ADD_GROUP("Vault", "");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "vault"), "set_vault", "is_vault");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "vault_max_height", PROPERTY_HINT_RANGE, "0,3,0.01,or_greater,suffix:m"), "set_vault_max_height", "get_vault_max_height");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "vault_max_depth", PROPERTY_HINT_RANGE, "0.05,2,0.01,or_greater,suffix:m"), "set_vault_max_depth", "get_vault_max_depth");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "vault_min_speed", PROPERTY_HINT_RANGE, "0,10,0.01,or_greater,suffix:m/s"), "set_vault_min_speed", "get_vault_min_speed");
	ADD_GROUP("Motion", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "low_duration", PROPERTY_HINT_RANGE, "0.05,3,0.01,or_greater,suffix:s"), "set_low_duration", "get_low_duration");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "high_duration", PROPERTY_HINT_RANGE, "0.05,3,0.01,or_greater,suffix:s"), "set_high_duration", "get_high_duration");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "vault_duration", PROPERTY_HINT_RANGE, "0.05,3,0.01,or_greater,suffix:s"), "set_vault_duration", "get_vault_duration");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "exit_speed", PROPERTY_HINT_RANGE, "0,10,0.01,or_greater,suffix:m/s"), "set_exit_speed", "get_exit_speed");
	ADD_GROUP("Clips", "");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "low_clip", PROPERTY_HINT_RESOURCE_TYPE, "Animation"), "set_low_clip", "get_low_clip");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "high_clip", PROPERTY_HINT_RESOURCE_TYPE, "Animation"), "set_high_clip", "get_high_clip");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "vault_clip", PROPERTY_HINT_RESOURCE_TYPE, "Animation"), "set_vault_clip", "get_vault_clip");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "hang_clip", PROPERTY_HINT_RESOURCE_TYPE, "Animation"), "set_hang_clip", "get_hang_clip");
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "clip_root_bone"), "set_clip_root_bone", "get_clip_root_bone");
	ADD_GROUP("Hanging", "");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "hang"), "set_hang", "is_hang");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "hang_first"), "set_hang_first", "is_hang_first");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hang_reach", PROPERTY_HINT_RANGE, "0.5,4,0.01,suffix:m"), "set_hang_reach", "get_hang_reach");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "shimmy_speed", PROPERTY_HINT_RANGE, "0,5,0.01,suffix:m/s"), "set_shimmy_speed", "get_shimmy_speed");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "wrap_corners"), "set_wrap_corners", "is_wrap_corners");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hang_jump_distance", PROPERTY_HINT_RANGE, "0,5,0.01,suffix:m"), "set_hang_jump_distance", "get_hang_jump_distance");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hang_jump_height", PROPERTY_HINT_RANGE, "0,4,0.01,suffix:m"), "set_hang_jump_height", "get_hang_jump_height");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hang_jump_depth", PROPERTY_HINT_RANGE, "0,6,0.01,suffix:m"), "set_hang_jump_depth", "get_hang_jump_depth");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hang_reach_up", PROPERTY_HINT_RANGE, "0,2.5,0.01,suffix:m"), "set_hang_reach_up", "get_hang_reach_up");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hang_brace_height", PROPERTY_HINT_RANGE, "0,1.5,0.01,suffix:m"), "set_hang_brace_height", "get_hang_brace_height");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hang_reach_side", PROPERTY_HINT_RANGE, "0,1.5,0.01,suffix:m"), "set_hang_reach_side", "get_hang_reach_side");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hold_min_width", PROPERTY_HINT_RANGE, "0,0.48,0.01,suffix:m"), "set_hold_min_width", "get_hold_min_width");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hang_leap_windup", PROPERTY_HINT_RANGE, "0,0.4,0.01,suffix:s"), "set_hang_leap_windup", "get_hang_leap_windup");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "leap_gravity", PROPERTY_HINT_RANGE, "0,20,0.1,or_greater,suffix:m/s²"), "set_leap_gravity", "get_leap_gravity");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "leap_push_force", PROPERTY_HINT_RANGE, "0,8,0.05,suffix:BW"), "set_leap_push_force", "get_leap_push_force");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "climb_pull_speed", PROPERTY_HINT_RANGE, "0,3,0.05,suffix:m/s"), "set_climb_pull_speed", "get_climb_pull_speed");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hang_step_up_height", PROPERTY_HINT_RANGE, "0,3,0.05,suffix:m"), "set_hang_step_up_height", "get_hang_step_up_height");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hang_side_dead_zone", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_hang_side_dead_zone", "get_hang_side_dead_zone");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "drop_to_hang"), "set_drop_to_hang", "is_drop_to_hang");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "drop_max_speed", PROPERTY_HINT_RANGE, "0,10,0.01,suffix:m/s"), "set_drop_max_speed", "get_drop_max_speed");
	ADD_GROUP("Ladders", "");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "ladders"), "set_ladders", "is_ladders");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "ladder_speed", PROPERTY_HINT_RANGE, "0,5,0.01,suffix:m/s"), "set_ladder_speed", "get_ladder_speed");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "ladder_reach", PROPERTY_HINT_RANGE, "0.05,2,0.01,suffix:m"), "set_ladder_reach", "get_ladder_reach");
	ADD_GROUP("Free Climbing", "");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "free_climb"), "set_free_climb", "is_free_climb");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "climb_mask", PROPERTY_HINT_LAYERS_3D_PHYSICS), "set_climb_mask", "get_climb_mask");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "climb_speed", PROPERTY_HINT_RANGE, "0,5,0.01,suffix:m/s"), "set_climb_speed", "get_climb_speed");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "climb_max_overhang", PROPERTY_HINT_RANGE, "0,60,0.5,degrees"), "set_climb_max_overhang", "get_climb_max_overhang");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "climb_jump_distance", PROPERTY_HINT_RANGE, "0,4,0.01,suffix:m"), "set_climb_jump_distance", "get_climb_jump_distance");
	ADD_GROUP("", "");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "debug_draw"), "set_debug_draw", "is_debug_draw");

	ADD_SIGNAL(MethodInfo("mantle_started", PropertyInfo(Variant::INT, "kind"), PropertyInfo(Variant::DICTIONARY, "ledge")));
	ADD_SIGNAL(MethodInfo("mantle_finished", PropertyInfo(Variant::INT, "kind")));
	ADD_SIGNAL(MethodInfo("mantle_cancelled", PropertyInfo(Variant::INT, "kind")));
	ADD_SIGNAL(MethodInfo("hang_started", PropertyInfo(Variant::DICTIONARY, "ledge")));
	ADD_SIGNAL(MethodInfo("hang_finished", PropertyInfo(Variant::BOOL, "climbed")));
	ADD_SIGNAL(MethodInfo("hang_transferred", PropertyInfo(Variant::DICTIONARY, "ledge"), PropertyInfo(Variant::INT, "how", PROPERTY_HINT_ENUM, "Outer Corner,Inner Corner,Jump Along,Jump Up,Drop,Jump Down,Jump Diagonal,Jump Back,Jump Corner,Reach Up")));
	ADD_SIGNAL(MethodInfo("hang_transfer_started", PropertyInfo(Variant::DICTIONARY, "ledge"), PropertyInfo(Variant::INT, "how", PROPERTY_HINT_ENUM, "Outer Corner,Inner Corner,Jump Along,Jump Up,Drop,Jump Down,Jump Diagonal,Jump Back,Jump Corner,Reach Up"), PropertyInfo(Variant::FLOAT, "duration"), PropertyInfo(Variant::INT, "lead_hand")));
	ADD_SIGNAL(MethodInfo("ladder_started", PropertyInfo(Variant::OBJECT, "ladder", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_DEFAULT, "FellowLadder3D")));
	ADD_SIGNAL(MethodInfo("ladder_finished", PropertyInfo(Variant::BOOL, "at_top")));
	ADD_SIGNAL(MethodInfo("climb_started"));
	ADD_SIGNAL(MethodInfo("climb_jumped", PropertyInfo(Variant::FLOAT, "distance")));
	ADD_SIGNAL(MethodInfo("climb_finished", PropertyInfo(Variant::BOOL, "at_top")));

	BIND_ENUM_CONSTANT(KIND_NONE);
	BIND_ENUM_CONSTANT(KIND_STEP);
	BIND_ENUM_CONSTANT(KIND_LOW);
	BIND_ENUM_CONSTANT(KIND_HIGH);
	BIND_ENUM_CONSTANT(KIND_VAULT);
	BIND_ENUM_CONSTANT(KIND_TOO_HIGH);
	BIND_ENUM_CONSTANT(KIND_BLOCKED);
	BIND_ENUM_CONSTANT(KIND_HANG);
	BIND_ENUM_CONSTANT(KIND_LADDER);
	BIND_ENUM_CONSTANT(KIND_CLIMB);
	BIND_ENUM_CONSTANT(TRANSFER_OUTER_CORNER);
	BIND_ENUM_CONSTANT(TRANSFER_INNER_CORNER);
	BIND_ENUM_CONSTANT(TRANSFER_JUMP_ALONG);
	BIND_ENUM_CONSTANT(TRANSFER_JUMP_UP);
	BIND_ENUM_CONSTANT(LEAP_UP);
	BIND_ENUM_CONSTANT(LEAP_ALONG);
	BIND_ENUM_CONSTANT(TRANSFER_DROP);
	BIND_ENUM_CONSTANT(TRANSFER_JUMP_DOWN);
	BIND_ENUM_CONSTANT(TRANSFER_JUMP_DIAGONAL);
	BIND_ENUM_CONSTANT(TRANSFER_JUMP_BACK);
	BIND_ENUM_CONSTANT(TRANSFER_JUMP_CORNER);
	BIND_ENUM_CONSTANT(TRANSFER_REACH_UP);
	BIND_ENUM_CONSTANT(TRANSFER_REACH_SIDE);
	BIND_ENUM_CONSTANT(TRANSFER_STEP_UP);
	BIND_ENUM_CONSTANT(KIND_MAX);
}

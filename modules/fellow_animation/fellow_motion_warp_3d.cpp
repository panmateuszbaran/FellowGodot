/**************************************************************************/
/*  fellow_motion_warp_3d.cpp                                             */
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

#include "fellow_motion_warp_3d.h"

#include "core/config/engine.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "scene/3d/node_3d.h"
#include "scene/3d/skeleton_3d.h"
#include "scene/animation/animation_player.h"
#include "scene/resources/animation.h"

static constexpr double TIME_EPSILON = 1e-5;

FellowMotionWarp3D::FellowMotionWarp3D() {
}

AnimationPlayer *FellowMotionWarp3D::_player() const {
	return animation_player_path.is_empty() ? nullptr : Object::cast_to<AnimationPlayer>(get_node_or_null(animation_player_path));
}

Node3D *FellowMotionWarp3D::_body() const {
	return body_path.is_empty() ? nullptr : Object::cast_to<Node3D>(get_node_or_null(body_path));
}

// The node whose space the root motion track's values are in: a bone's skeleton, or a node's parent.
Node3D *FellowMotionWarp3D::_track_space() const {
	AnimationPlayer *player = _player();
	if (!player) {
		return nullptr;
	}
	const NodePath track = player->get_root_motion_track();
	Node *root = player->get_node_or_null(player->get_root_node());
	if (!root || track.is_empty()) {
		return nullptr;
	}
	Node *node = root->get_node_or_null(NodePath(track.get_concatenated_names()));
	if (!node) {
		return nullptr;
	}
	if (track.get_subname_count() == 0) {
		node = node->get_parent();
	}
	return Object::cast_to<Node3D>(node);
}

void FellowMotionWarp3D::_follow(const StringName &p_name) {
	clip_name = p_name;
	clip.unref();
	root_track = -1;
	root_rotation_track = -1;
	windows.clear();
	if (active_window != StringName()) {
		const StringName left = active_window; // (another clip in the middle of a window)
		active_window = StringName();
		emit_signal(SNAME("window_finished"), left);
	}
	AnimationPlayer *player = _player();
	if (!player || p_name == StringName() || !player->has_animation(p_name)) {
		return;
	}
	clip = player->get_animation(p_name);
	if (clip.is_null()) {
		return;
	}
	root_track = clip->find_track(player->get_root_motion_track(), Animation::TYPE_POSITION_3D);
	root_rotation_track = clip->find_track(player->get_root_motion_track(), Animation::TYPE_ROTATION_3D);
	const PackedStringArray markers = clip->get_marker_names();
	for (const String &m : markers) {
		if (!m.ends_with("_end")) {
			continue;
		}
		Window w;
		w.name = m.substr(0, m.length() - 4);
		w.end = clip->get_marker_time(m);
		const StringName start = StringName(String(w.name) + "_start");
		w.start = clip->has_marker(start) ? clip->get_marker_time(start) : 0.0;
		if (w.end > w.start) {
			windows.push_back(w);
		}
	}
}

Vector3 FellowMotionWarp3D::_root_at(double p_time) const {
	Vector3 p;
	if (clip.is_valid() && root_track >= 0) {
		clip->try_position_track_interpolate(root_track, CLAMP(p_time, 0.0, clip->get_length()), &p);
	}
	return p * motion_scale; // (a bone's track: as the mixer, times its skeleton's motion_scale)
}

// The clip's root's turn from p_from to p_to (identity without a rotation track): its rotation at p_from, inverted, by
// its rotation at p_to, as AnimationMixer composes a step's root motion rotation.
Quaternion FellowMotionWarp3D::_turn_between(double p_from, double p_to) const {
	if (root_rotation_track < 0 || clip.is_null()) {
		return Quaternion();
	}
	Quaternion q0;
	Quaternion q1;
	const double length = clip->get_length();
	if (clip->try_rotation_track_interpolate(root_rotation_track, CLAMP(p_from, 0.0, length), &q0) != OK ||
			clip->try_rotation_track_interpolate(root_rotation_track, CLAMP(p_to, 0.0, length), &q1) != OK) {
		return Quaternion();
	}
	return (q0.inverse() * q1).normalized();
}

// Connected to the player's mixer_applied: each time it has played a step (its root motion that step's), the clip's
// last step included (it has stopped by then; its position is the clip's end).
void FellowMotionWarp3D::_connect_player(bool p_connect) {
	AnimationPlayer *player = p_connect ? _player() : nullptr;
	const ObjectID id = player ? player->get_instance_id() : ObjectID();
	if (id == connected_player) {
		return;
	}
	AnimationPlayer *old = ObjectDB::get_instance<AnimationPlayer>(connected_player);
	const Callable step = callable_mp(this, &FellowMotionWarp3D::_step);
	if (old && old->is_connected(SNAME("mixer_applied"), step)) {
		old->disconnect(SNAME("mixer_applied"), step);
	}
	connected_player = id;
	if (player) {
		player->connect(SNAME("mixer_applied"), step);
	}
	clip_name = StringName();
	last_time = -1.0;
}

// Milestone 467 (decision 0621): the targets and facings of windows that follow nodes — a node's place, its -Z flattened
// onto the ground (none while it points up or down).
void FellowMotionWarp3D::_read_nodes() {
	for (const KeyValue<Variant, Variant> &kv : target_nodes) {
		if (const Node3D *n = Object::cast_to<Node3D>(get_node_or_null(NodePath(kv.value)))) {
			targets[StringName(kv.key)] = n->get_global_position();
		}
	}
	for (const KeyValue<Variant, Variant> &kv : facing_nodes) {
		if (const Node3D *n = Object::cast_to<Node3D>(get_node_or_null(NodePath(kv.value)))) {
			Vector3 f = -n->get_global_basis().get_column(2);
			f.y = 0.0f;
			if (f.length() > 1e-4f) {
				facings[StringName(kv.key)] = f.normalized();
			}
		}
	}
}

void FellowMotionWarp3D::set_target_nodes(const Dictionary &p_nodes) {
	target_nodes = p_nodes;
	update_configuration_warnings();
}

void FellowMotionWarp3D::set_facing_nodes(const Dictionary &p_nodes) {
	facing_nodes = p_nodes;
	update_configuration_warnings();
}

void FellowMotionWarp3D::_step() {
	last_motion = Vector3();
	AnimationPlayer *player = _player();
	Node3D *body = _body();
	// (milestone 467: not in the editor — a clip previewed in the Animation panel had moved the edited body for good)
	if (!enabled || !player || !body || !body->is_inside_tree() || player->get_assigned_animation() == StringName() ||
			Engine::get_singleton()->is_editor_hint()) {
		last_time = -1.0;
		return;
	}
	_read_nodes();
	const StringName name = player->get_assigned_animation();
	if (name != clip_name) {
		_follow(name);
		last_time = -1.0;
	}
	const double t = player->get_current_animation_position();
	Node3D *space = _track_space();
	Skeleton3D *skeleton = Object::cast_to<Skeleton3D>(space);
	motion_scale = skeleton && player->get_root_motion_track().get_subname_count() > 0 ? skeleton->get_motion_scale() : 1.0f;
	// (the track's space to the world: its scale too, a model imported at a hundredth moving a hundredth as far)
	const Basis to_world = space ? space->get_global_basis() : body->get_global_basis();
	// Milestone 465 (decision 0619): the clip's frame — the body's, less the clip's own turn (its root's rotation
	// track) the body has followed since the clip began. The root's positions are in its parent's space, which the
	// root's rotation does not turn: a clip turning as it walks round a corner goes round it once, not twice (as
	// AnimationMixer.get_root_motion_rotation_accumulator()'s example). Without a rotation track, the body's.
	if (last_time < 0.0) {
		clip_turn = Quaternion();
	}
	const Basis frame = to_world * Basis(clip_turn.inverse());
	Vector3 own = player->get_root_motion_position();
	Quaternion own_turn = player->get_root_motion_rotation();
	if (player->is_root_motion_local() && root_rotation_track >= 0 && clip.is_valid()) {
		// (the player's position turned into the root's frame at the step's end: back into its parent's space)
		Quaternion q;
		if (clip->try_rotation_track_interpolate(root_rotation_track, CLAMP(t, 0.0, clip->get_length()), &q) == OK) {
			own = Basis(q).xform(own);
		}
	}
	Vector3 motion = frame.xform(own);
	if (!player->is_playing() && root_track >= 0 && last_time >= 0.0 && t > last_time) {
		// The clip's last step: the player, stopping at the clip's end, has cleared its root motion before mixer_applied.
		motion = frame.xform(_root_at(t) - _root_at(last_time));
		own_turn = _turn_between(last_time, t);
	}
	StringName in_window;
	float turn_extra = 0.0f; // (milestone 465: this step's turn about the up axis beyond the clip's, for a facing)
	if (root_track >= 0 && last_time >= 0.0 && t >= last_time) {
		for (const Window &w : windows) {
			// (a step that ends within a hundred-thousandth of a second of the window's end ends it: the player's time adds
			// up its steps, and 27 steps of 1/30 s come to 0.8999999)
			const bool ends = t >= w.end - TIME_EPSILON;
			const bool has_place = targets.has(w.name);
			const bool has_facing = facings.has(w.name);
			if (!(last_time < w.end - TIME_EPSILON && t > w.start) || !(has_place || has_facing)) {
				continue;
			}
			// This frame's motion: the clip's before the window, the warped part within it, the clip's after it.
			const double t0 = MAX(last_time, w.start);
			const double t1 = ends ? w.end : t;
			const Vector3 before = t0 > last_time ? frame.xform(_root_at(t0) - _root_at(last_time)) : Vector3();
			const Vector3 inside = frame.xform(_root_at(t1) - _root_at(t0));
			const Vector3 after = t > t1 ? frame.xform(_root_at(t) - _root_at(t1)) : Vector3(); // (t short of the end: none)
			const Vector3 clip_rest = frame.xform(_root_at(w.end) - _root_at(t0));
			const Vector3 here = body->get_global_position() + before;
			// (a window with a facing alone keeps the clip's way)
			const Vector3 want_rest = has_place ? targets[w.name] - here : clip_rest;
			if (active_window != w.name) {
				active_window = w.name;
				window_offset = want_rest - clip_rest;
				emit_signal(SNAME("window_started"), w.name);
			}
			Vector3 mapped;
			if (ends) {
				mapped = want_rest; // (the window's last frame: exactly onto the target)
			} else {
				const float share = float((t1 - t0) / MAX(w.end - t0, 1e-6));
				// Up: the clip's rise scaled onto the rest of the way up (a higher ledge, a higher jump), or, where the clip
				// barely rises or would be scaled past max_scale or turned round, the difference spread over the time.
				const float cy = clip_rest.y;
				const float gy = want_rest.y;
				float my = inside.y + (gy - cy) * share;
				if (Math::abs(cy) > 0.05f && gy / cy >= 0.0f && gy / cy <= max_scale) {
					my = inside.y * (gy / cy);
				}
				// Across: the clip's way turned onto the target's and scaled to its length, or the difference spread.
				const Vector2 ch(clip_rest.x, clip_rest.z);
				const Vector2 gh(want_rest.x, want_rest.z);
				const Vector2 ih(inside.x, inside.z);
				Vector2 mh = ih + (gh - ch) * share;
				if (ch.length() > 0.05f && gh.length() / ch.length() <= max_scale) {
					mh = ih.rotated(gh.angle() - ch.angle()) * (gh.length() / ch.length());
				}
				mapped = Vector3(mh.x, my, mh.y);
			}
			motion = before + mapped + after;
			if (has_facing) {
				// Milestone 465 (decision 0619): the body turned, beyond the clip's own turn (its root's rotation track)
				// for the rest of the window, onto the facing by the window's end — spread over the window's time, as a
				// way the clip barely makes.
				Vector3 fwd = -body->get_global_basis().get_column(2);
				fwd.y = 0.0f;
				if (fwd.length() > 1e-4f) {
					fwd.normalize();
					if (root_rotation_track >= 0) {
						// (the body as it will face at the window's end with the clip's own turn from here)
						const Basis turn = to_world.orthonormalized();
						fwd = (turn * Basis(_turn_between(last_time, w.end)) * turn.transposed()).xform(fwd);
						fwd.y = 0.0f;
						fwd = fwd.length() > 1e-4f ? fwd.normalized() : -body->get_global_basis().get_column(2);
					}
					const Vector3 want = facings[w.name];
					const float rest = Math::atan2(fwd.cross(want).y, fwd.dot(want));
					const float share = ends ? 1.0f : float((t1 - t0) / MAX(w.end - t0, 1e-6));
					turn_extra = rest * share;
					if (ends && t > t1) {
						// (the clip's way past the window's end, in this step, in its frame turned with the body)
						motion = before + mapped + Basis(Vector3(0, 1, 0), turn_extra).xform(after);
					}
				}
			}
			in_window = ends ? StringName() : w.name;
			break; // (one window at a time: the first one this frame reaches)
		}
	}
	last_time = t;
	last_motion = motion;
	if (apply_motion) {
		body->set_global_position(body->get_global_position() + motion);
		if (!own_turn.is_equal_approx(Quaternion())) {
			const Basis turn = to_world.orthonormalized();
			const Basis r = turn * Basis(own_turn) * turn.transposed();
			body->set_global_basis(r * body->get_global_basis());
		}
		if (turn_extra != 0.0f) {
			body->set_global_basis(Basis(Vector3(0, 1, 0), turn_extra) * body->get_global_basis());
		}
	}
	last_turn = turn_extra;
	clip_turn = (clip_turn * own_turn).normalized();
	// (after the body has moved: at a window's end it is on its target)
	if (in_window == StringName() && active_window != StringName()) {
		const StringName finished = active_window;
		active_window = StringName();
		emit_signal(SNAME("window_finished"), finished);
	}
}

void FellowMotionWarp3D::set_animation_player_path(const NodePath &p_path) {
	animation_player_path = p_path;
	if (is_inside_tree() && is_ready()) {
		_connect_player(true);
	}
	update_configuration_warnings();
}

void FellowMotionWarp3D::set_target(const StringName &p_name, const Vector3 &p_position) {
	targets[p_name] = p_position;
}

Vector3 FellowMotionWarp3D::get_target(const StringName &p_name) const {
	const Vector3 *t = targets.getptr(p_name);
	return t ? *t : Vector3();
}

void FellowMotionWarp3D::remove_target(const StringName &p_name) {
	targets.erase(p_name);
}

void FellowMotionWarp3D::clear_targets() {
	targets.clear();
	facings.clear();
}

void FellowMotionWarp3D::set_target_facing(const StringName &p_name, const Vector3 &p_direction) {
	const Vector3 d(p_direction.x, 0.0f, p_direction.z);
	ERR_FAIL_COND_MSG(d.length() < 1e-4f, "A facing needs a horizontal direction.");
	facings[p_name] = d.normalized();
}

Vector3 FellowMotionWarp3D::get_target_facing(const StringName &p_name) const {
	const Vector3 *f = facings.getptr(p_name);
	return f ? *f : Vector3();
}

void FellowMotionWarp3D::remove_target_facing(const StringName &p_name) {
	facings.erase(p_name);
}

PackedStringArray FellowMotionWarp3D::get_target_names() const {
	PackedStringArray out;
	for (const KeyValue<StringName, Vector3> &kv : targets) {
		out.push_back(kv.key);
	}
	for (const KeyValue<StringName, Vector3> &kv : facings) {
		if (!targets.has(kv.key)) {
			out.push_back(kv.key); // (a window with a facing alone)
		}
	}
	return out;
}

TypedArray<Dictionary> FellowMotionWarp3D::get_windows(const Ref<Animation> &p_animation) const {
	TypedArray<Dictionary> out;
	if (p_animation.is_null()) {
		return out;
	}
	const PackedStringArray markers = p_animation->get_marker_names();
	for (const String &m : markers) {
		if (!m.ends_with("_end")) {
			continue;
		}
		const String name = m.substr(0, m.length() - 4);
		const double end = p_animation->get_marker_time(m);
		const double start = p_animation->has_marker(StringName(name + "_start")) ? p_animation->get_marker_time(StringName(name + "_start")) : 0.0;
		if (end > start) {
			Dictionary d;
			d["name"] = StringName(name);
			d["start"] = start;
			d["end"] = end;
			out.push_back(d);
		}
	}
	return out;
}

PackedStringArray FellowMotionWarp3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node::get_configuration_warnings();
	AnimationPlayer *player = _player();
	if (!player) {
		warnings.push_back(RTR("Set animation_player_path to the AnimationPlayer that plays the clips with windows."));
	} else {
		if (player->get_root_motion_track().is_empty()) {
			warnings.push_back(RTR("The AnimationPlayer has no root_motion_track: there is no root motion to warp."));
		}
	}
	if (!_body()) {
		warnings.push_back(RTR("body_path does not lead to a Node3D: nothing to move."));
	}
	for (const Dictionary *d : { &target_nodes, &facing_nodes }) {
		for (const KeyValue<Variant, Variant> &kv : *d) {
			if (!Object::cast_to<Node3D>(get_node_or_null(NodePath(kv.value)))) {
				warnings.push_back(vformat(RTR("%s: the window \"%s\"'s node (%s) is not a Node3D in the scene."), d == &target_nodes ? "target_nodes" : "facing_nodes", String(kv.key), String(kv.value)));
			}
		}
	}
	return warnings;
}

void FellowMotionWarp3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			if (is_ready()) {
				_connect_player(true); // (back in the tree)
			}
		} break;
		case NOTIFICATION_READY: {
			_connect_player(true);
		} break;
		case NOTIFICATION_EXIT_TREE: {
			_connect_player(false);
		} break;
	}
}

void FellowMotionWarp3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_animation_player_path", "path"), &FellowMotionWarp3D::set_animation_player_path);
	ClassDB::bind_method(D_METHOD("get_animation_player_path"), &FellowMotionWarp3D::get_animation_player_path);
	ClassDB::bind_method(D_METHOD("set_body_path", "path"), &FellowMotionWarp3D::set_body_path);
	ClassDB::bind_method(D_METHOD("get_body_path"), &FellowMotionWarp3D::get_body_path);
	ClassDB::bind_method(D_METHOD("set_apply_motion", "apply"), &FellowMotionWarp3D::set_apply_motion);
	ClassDB::bind_method(D_METHOD("is_applying_motion"), &FellowMotionWarp3D::is_applying_motion);
	ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &FellowMotionWarp3D::set_enabled);
	ClassDB::bind_method(D_METHOD("is_enabled"), &FellowMotionWarp3D::is_enabled);
	ClassDB::bind_method(D_METHOD("set_max_scale", "scale"), &FellowMotionWarp3D::set_max_scale);
	ClassDB::bind_method(D_METHOD("get_max_scale"), &FellowMotionWarp3D::get_max_scale);
	ClassDB::bind_method(D_METHOD("set_target", "name", "position"), &FellowMotionWarp3D::set_target);
	ClassDB::bind_method(D_METHOD("get_target", "name"), &FellowMotionWarp3D::get_target);
	ClassDB::bind_method(D_METHOD("has_target", "name"), &FellowMotionWarp3D::has_target);
	ClassDB::bind_method(D_METHOD("remove_target", "name"), &FellowMotionWarp3D::remove_target);
	ClassDB::bind_method(D_METHOD("clear_targets"), &FellowMotionWarp3D::clear_targets);
	ClassDB::bind_method(D_METHOD("get_target_names"), &FellowMotionWarp3D::get_target_names);
	ClassDB::bind_method(D_METHOD("set_target_facing", "name", "direction"), &FellowMotionWarp3D::set_target_facing);
	ClassDB::bind_method(D_METHOD("get_target_facing", "name"), &FellowMotionWarp3D::get_target_facing);
	ClassDB::bind_method(D_METHOD("has_target_facing", "name"), &FellowMotionWarp3D::has_target_facing);
	ClassDB::bind_method(D_METHOD("remove_target_facing", "name"), &FellowMotionWarp3D::remove_target_facing);
	ClassDB::bind_method(D_METHOD("get_last_turn"), &FellowMotionWarp3D::get_last_turn);
	ClassDB::bind_method(D_METHOD("set_target_nodes", "nodes"), &FellowMotionWarp3D::set_target_nodes);
	ClassDB::bind_method(D_METHOD("get_target_nodes"), &FellowMotionWarp3D::get_target_nodes);
	ClassDB::bind_method(D_METHOD("set_facing_nodes", "nodes"), &FellowMotionWarp3D::set_facing_nodes);
	ClassDB::bind_method(D_METHOD("get_facing_nodes"), &FellowMotionWarp3D::get_facing_nodes);
	ClassDB::bind_method(D_METHOD("get_windows", "animation"), &FellowMotionWarp3D::get_windows);
	ClassDB::bind_method(D_METHOD("get_active_window"), &FellowMotionWarp3D::get_active_window);
	ClassDB::bind_method(D_METHOD("get_last_motion"), &FellowMotionWarp3D::get_last_motion);
	ClassDB::bind_method(D_METHOD("get_last_window_offset"), &FellowMotionWarp3D::get_last_window_offset);

	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "animation_player_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "AnimationPlayer"), "set_animation_player_path", "get_animation_player_path");
	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "body_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"), "set_body_path", "get_body_path");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "apply_motion"), "set_apply_motion", "is_applying_motion");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_scale", PROPERTY_HINT_RANGE, "1,16,0.1"), "set_max_scale", "get_max_scale");
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "target_nodes", PROPERTY_HINT_DICTIONARY_TYPE, "StringName;NodePath"), "set_target_nodes", "get_target_nodes");
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "facing_nodes", PROPERTY_HINT_DICTIONARY_TYPE, "StringName;NodePath"), "set_facing_nodes", "get_facing_nodes");

	ADD_SIGNAL(MethodInfo("window_started", PropertyInfo(Variant::STRING_NAME, "name")));
	ADD_SIGNAL(MethodInfo("window_finished", PropertyInfo(Variant::STRING_NAME, "name")));
}

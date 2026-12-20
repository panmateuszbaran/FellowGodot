/**************************************************************************/
/*  fellow_motion_warp_3d.h                                               */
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

#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"
#include "core/variant/typed_array.h"
#include "scene/main/node.h"
#include "scene/resources/animation.h"

class AnimationPlayer;
class Node3D;

// FellowEngine (milestone 457, decision 0615): motion warping. An animation's root motion bent, within windows its markers
// mark, so that the character reaches a target the game gives at each window's end: a climb authored for one height
// reaching a ledge of another, a strike its foe, a sit its chair. A window is two markers on the clip, `<name>_start` and
// `<name>_end` (or `<name>_end` alone: from the clip's start); the target is set by name. Within a window the rest of the
// clip's way to the window's end is mapped onto the rest of the way to the target, each frame: its rise scaled (a higher
// ledge, a higher jump), its way across turned and scaled; where the clip barely moves along one, the difference is
// spread over the window's time. Outside the windows the root motion is the clip's. The node moves its body by it
// (apply_motion), or leaves the motion to the game (get_last_motion()).
class FellowMotionWarp3D : public Node {
	GDCLASS(FellowMotionWarp3D, Node);

public:
	struct Window {
		StringName name;
		double start = 0.0;
		double end = 0.0;
	};

private:
	NodePath animation_player_path;
	NodePath body_path = NodePath("..");
	bool apply_motion = true;
	bool enabled = true;
	float max_scale = 4.0f; // the most a clip's motion along an axis is scaled by (beyond: spread over the time)
	HashMap<StringName, Vector3> targets; // world: where the body's origin is to be at the window's end
	HashMap<StringName, Vector3> facings; // (milestone 465: world, horizontal: the body's -Z at the window's end)
	// Milestone 467 (decision 0621): windows whose target, or facing, is a node's in the scene (window name: NodePath),
	// read each step.
	Dictionary target_nodes;
	Dictionary facing_nodes;
	void _read_nodes();

	// The clip being followed.
	StringName clip_name;
	Ref<Animation> clip;
	int root_track = -1;
	int root_rotation_track = -1; // (milestone 465: the clip's own turn, for a window's facing and the clip's frame)
	Quaternion clip_turn; // (milestone 465: the clip's turn the body has followed since the clip began)
	double last_time = -1.0;
	LocalVector<Window> windows;
	StringName active_window;
	Vector3 last_motion;
	Vector3 window_offset; // the window's first frame: how far the clip alone would have missed its target
	ObjectID connected_player;
	float last_turn = 0.0f; // (milestone 465: the last step's turn beyond the clip's, radians about the up axis)
	float motion_scale = 1.0f;

	AnimationPlayer *_player() const;
	Node3D *_body() const;
	Node3D *_track_space() const;
	void _follow(const StringName &p_name);
	Vector3 _root_at(double p_time) const;
	Quaternion _turn_between(double p_from, double p_to) const;
	void _connect_player(bool p_connect);
	void _step();

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_animation_player_path(const NodePath &p_path);
	NodePath get_animation_player_path() const { return animation_player_path; }
	void set_body_path(const NodePath &p_path) { body_path = p_path; }
	NodePath get_body_path() const { return body_path; }
	void set_apply_motion(bool p_apply) { apply_motion = p_apply; }
	bool is_applying_motion() const { return apply_motion; }
	void set_enabled(bool p_enabled) { enabled = p_enabled; }
	bool is_enabled() const { return enabled; }
	void set_max_scale(float p_scale) { max_scale = MAX(1.0f, p_scale); }
	float get_max_scale() const { return max_scale; }

	void set_target(const StringName &p_name, const Vector3 &p_position);
	Vector3 get_target(const StringName &p_name) const;
	bool has_target(const StringName &p_name) const { return targets.has(p_name); }
	void remove_target(const StringName &p_name);
	void clear_targets();
	PackedStringArray get_target_names() const;
	// Milestone 465 (decision 0619): a window's facing — the way the body's -Z is to point (horizontal) at its end.
	void set_target_facing(const StringName &p_name, const Vector3 &p_direction);
	Vector3 get_target_facing(const StringName &p_name) const;
	bool has_target_facing(const StringName &p_name) const { return facings.has(p_name); }
	void remove_target_facing(const StringName &p_name);

	// The clip's windows (from its markers) and the root's place in the clip at a time (skeleton space, from its start).
	TypedArray<Dictionary> get_windows(const Ref<Animation> &p_animation) const;
	StringName get_active_window() const { return active_window; }
	Vector3 get_last_motion() const { return last_motion; }
	Vector3 get_last_window_offset() const { return window_offset; }
	float get_last_turn() const { return last_turn; }
	void set_target_nodes(const Dictionary &p_nodes);
	Dictionary get_target_nodes() const { return target_nodes; }
	void set_facing_nodes(const Dictionary &p_nodes);
	Dictionary get_facing_nodes() const { return facing_nodes; }

	PackedStringArray get_configuration_warnings() const override;

	FellowMotionWarp3D();
};

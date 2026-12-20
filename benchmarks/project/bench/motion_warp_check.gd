extends SceneTree
## FellowEngine milestone 457 check (decision 0615): FellowMotionWarp3D bending a clip's root motion onto targets.
##
##   godot --path benchmarks/project --headless --fixed-fps 60 -s res://bench/motion_warp_check.gd
##
## One clip, made here: a climb authored for a 1.9 m ledge 0.75 m ahead — a run-up (0-0.4 s), a jump to the hands' contact
## (0.4-0.9 s: the window, markers `ledge_start` and `ledge_end`; the body's origin then 0.4 m under the top and 0.15 m
## short of the wall), the pull-up onto the top (to 1.5 s) and a step on (to 2 s). Lanes, each a body with the clip on
## an AnimationPlayer (its root motion) and a FellowMotionWarp3D: ledges of 0.75, 1.5, 2.5 and 1.9 m (that one 1.2 m
## ahead), the target at the window's end where the clip has the body at contact; a body turned 90 degrees; a ledge that
## rises 0.3 m while the body is in the air (the target moved at 0.6 s); the clip on a skeleton's root bone, in
## centimetres, the skeleton scaled to a hundredth (a 1.5 m ledge); and a lane without a target (the clip as authored).
## Milestone 465 (decision 0619), a window's facing and a clip that turns: a 1.5 m ledge with the body to face 90
## degrees left at the window's end; the clip turning 45 degrees right through its window (its root's rotation track)
## with the body to face straight ahead; a facing alone (no place), turning the body round; the turning clip without
## targets (the body is to end where the clip's root does, turned as it), and with the player's root motion local, with
## and without a target. Milestone 467 (decision 0621): the target a node's (target_nodes), moved during the jump, and a
## node's place and facing (facing_nodes). For each: where the body was at the window's end against its target, where it
## ended against the top, its path before the window against the clip's, its fastest speed up, and for a facing its
## facing at the window's end against the target's and its fastest turn beyond the clip's. One JSON line:
## MOTION_WARP_CHECK {...}; exit code 1 when a lane misses by more than a millimetre (a facing by more than a hundredth
## of a degree) or moves before its window otherwise than the clip.
##
##   godot --path benchmarks/project --headless --fixed-fps 30 -s res://bench/motion_warp_check.gd -- --ticks=30
##       [--dump=<file.json>: each lane's path, forward, up and right from its start and its turn to the left in
##       degrees, a point a step]

const CLIP_LEDGE := 1.9 # m: the ledge the clip was made for
const CONTACT_BELOW := 0.4 # m: the body's origin under the top at the hands' contact
const CONTACT_SHORT := 0.15 # m: and short of the wall
const LANES := [
	{"name": "0.75 m", "height": 0.75, "ahead": 0.75},
	{"name": "1.5 m", "height": 1.5, "ahead": 0.75},
	{"name": "2.5 m", "height": 2.5, "ahead": 0.75},
	{"name": "1.9 m, 1.2 m ahead", "height": 1.9, "ahead": 1.2},
	{"name": "2.2 m, turned 90 degrees", "height": 2.2, "ahead": 0.75, "yaw": 90.0},
	{"name": "1.5 m rising 0.3 m", "height": 1.5, "ahead": 0.75, "rise": 0.3},
	{"name": "1.5 m, a bone in centimetres", "height": 1.5, "ahead": 0.75, "bone": true},
	{"name": "1.5 m, facing 90 degrees left", "height": 1.5, "ahead": 0.75, "facing": 90.0},
	{"name": "1.5 m, the clip turning 45 degrees right, facing ahead", "height": 1.5, "ahead": 0.75, "clip_turn": 45.0,
			"facing": 0.0},
	{"name": "a facing alone, turned round", "height": 1.9, "ahead": 0.75, "facing": 180.0, "place": false},
	{"name": "no target, the clip turning 45 degrees right", "height": -1.0, "clip_turn": 45.0},
	{"name": "no target, the clip turning, its root motion local", "height": -1.0, "clip_turn": 45.0, "local": true},
	{"name": "1.5 m, the clip turning, its root motion local", "height": 1.5, "ahead": 0.75, "clip_turn": 45.0,
			"local": true},
	{"name": "1.5 m rising 0.3 m, a node's place", "height": 1.5, "ahead": 0.75, "rise": 0.3, "node": true},
	{"name": "1.5 m, a node's place and facing (90 degrees left)", "height": 1.5, "ahead": 0.75, "facing": 90.0,
			"node": true},
	{"name": "no target", "height": -1.0, "ahead": 0.75},
]

var lanes: Array = []
var frame := 0
var clip: Animation
var dump_path := ""


## The clip's root's turn about the up axis at p_time (radians; none without a rotation track).
func _clip_yaw(p_clip: Animation, p_time: float) -> float:
	var rt := p_clip.find_track(NodePath("Root"), Animation.TYPE_ROTATION_3D)
	return 0.0 if rt < 0 else p_clip.rotation_track_interpolate(rt, p_time).get_euler().y


func _clip(p_path := "Root", p_unit := 1.0, p_turn_deg := 0.0) -> Animation:
	var a := Animation.new()
	a.length = 2.0
	var tr := a.add_track(Animation.TYPE_POSITION_3D)
	a.track_set_path(tr, p_path)
	# (forward is -Z; the origin at the feet)
	a.position_track_insert_key(tr, 0.0, Vector3.ZERO)
	a.position_track_insert_key(tr, 0.4, Vector3(0, 0.0, -0.3) * p_unit)
	a.position_track_insert_key(tr, 0.6, Vector3(0, 0.7, -0.45) * p_unit)
	a.position_track_insert_key(tr, 0.9, Vector3(0, CLIP_LEDGE - CONTACT_BELOW, -(0.75 - CONTACT_SHORT)) * p_unit)
	a.position_track_insert_key(tr, 1.5, Vector3(0, CLIP_LEDGE, -0.95) * p_unit)
	a.position_track_insert_key(tr, 2.0, Vector3(0, CLIP_LEDGE, -1.3) * p_unit)
	if p_turn_deg != 0.0:
		# (milestone 465: the clip turning right through its window, as its root's rotation)
		var rt := a.add_track(Animation.TYPE_ROTATION_3D)
		a.track_set_path(rt, p_path)
		a.rotation_track_insert_key(rt, 0.0, Quaternion())
		a.rotation_track_insert_key(rt, 0.4, Quaternion())
		a.rotation_track_insert_key(rt, 0.9, Quaternion(Vector3.UP, deg_to_rad(-p_turn_deg)))
		a.rotation_track_insert_key(rt, 2.0, Quaternion(Vector3.UP, deg_to_rad(-p_turn_deg)))
	a.add_marker("ledge_start", 0.4)
	a.add_marker("ledge_end", 0.9)
	return a


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--ticks="):
			Engine.physics_ticks_per_second = int(a.get_slice("=", 1))
		elif a.begins_with("--dump="):
			dump_path = a.get_slice("=", 1)
	clip = _clip()
	var root3d := Node3D.new()
	get_root().add_child(root3d)
	for i in LANES.size():
		var spec: Dictionary = LANES[i]
		var body := Node3D.new()
		body.position = Vector3(i * 3.0, 0, 0)
		body.rotation.y = deg_to_rad(float(spec.get("yaw", 0.0)))
		root3d.add_child(body)
		var model := Node3D.new()
		model.name = "Model"
		body.add_child(model)
		var track := "Root"
		var lane_clip := clip
		if spec.get("bone", false):
			# (an import in centimetres: the skeleton at a hundredth, its root bone's track in hundreds)
			var skeleton := Skeleton3D.new()
			skeleton.name = "Skeleton3D"
			skeleton.scale = Vector3.ONE * 0.01
			skeleton.add_bone("Root")
			model.add_child(skeleton)
			track = "Skeleton3D:Root"
			lane_clip = _clip(track, 100.0)
		else:
			if spec.has("clip_turn"):
				lane_clip = _clip("Root", 1.0, float(spec["clip_turn"]))
			var root := Node3D.new()
			root.name = "Root"
			model.add_child(root)
		var player := AnimationPlayer.new()
		model.add_child(player)
		var lib := AnimationLibrary.new()
		lib.add_animation("climb", lane_clip)
		player.add_animation_library("", lib)
		player.root_motion_track = NodePath(track)
		player.root_motion_local = spec.get("local", false)
		player.callback_mode_process = AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS
		var warp := FellowMotionWarp3D.new()
		body.add_child(warp)
		warp.animation_player_path = warp.get_path_to(player)
		var start := body.position
		var target := Vector3()
		var turn := Basis(Vector3.UP, body.rotation.y)
		if float(spec["height"]) >= 0.0:
			target = start + turn * Vector3(0, float(spec["height"]) - CONTACT_BELOW, -(float(spec["ahead"]) - CONTACT_SHORT))
			if spec.get("place", true) and not spec.get("node", false):
				warp.set_target("ledge", target)
		var facing := Vector3()
		if spec.has("facing"):
			# (milestone 465: the way the body is to face at the window's end, turned left by "facing" degrees)
			facing = turn * Basis(Vector3.UP, deg_to_rad(float(spec["facing"]))) * Vector3(0, 0, -1)
			if not spec.get("node", false):
				warp.set_target_facing("ledge", facing)
		var marker: Node3D = null
		if spec.get("node", false):
			# (milestone 467, decision 0621: the window's target a node's — its place, and its -Z the facing)
			marker = Node3D.new()
			root3d.add_child(marker)
			marker.position = target
			if spec.has("facing"):
				marker.basis = Basis.looking_at(facing, Vector3.UP)
				warp.facing_nodes = {&"ledge": warp.get_path_to(marker)}
			warp.target_nodes = {&"ledge": warp.get_path_to(marker)}
		lanes.append({"spec": spec, "body": body, "player": player, "warp": warp, "start": start, "target": target,
				"turn": turn, "facing": facing, "path": [], "at_end": null, "facing_off": null, "max_up": 0.0,
				"started": false, "marker": marker})
		# Where the body was at the window's end (0.9 s): its place after the step that passed it, less the clip's way
		# from 0.9 s to that step's time (after the window, the clip's own).
		warp.window_finished.connect(func(_n: StringName) -> void:
			var t := player.current_animation_position
			var past := clip.position_track_interpolate(0, t) - clip.position_track_interpolate(0, 0.9) # (in metres)
			# (the clip's way after the window in its frame: the body's facing less the clip's own turn — milestone 465)
			var clip_frame := body.global_rotation.y - _clip_yaw(lane_clip, t)
			lanes[i]["at_end"] = body.position - Basis(Vector3.UP, clip_frame) * past
			if lanes[i]["spec"].has("facing"):
				var f := -body.global_basis.z
				f.y = 0.0
				var want: Vector3 = lanes[i]["facing"]
				lanes[i]["facing_off"] = rad_to_deg(atan2(f.normalized().cross(want).y, f.normalized().dot(want))))


func _physics_process(delta: float) -> bool:
	frame += 1
	for lane: Dictionary in lanes:
		var player: AnimationPlayer = lane["player"]
		if not lane["started"]:
			player.play("climb")
			lane["started"] = true
		var body: Node3D = lane["body"]
		var path: Array = lane["path"]
		var warp: FellowMotionWarp3D = lane["warp"]
		if lane["spec"].has("rise") and player.is_playing() and player.current_animation_position >= 0.6 \
				and not lane.has("risen"):
			lane["risen"] = true
			lane["target"] = (lane["target"] as Vector3) + Vector3(0, float(lane["spec"]["rise"]), 0)
			if lane["marker"] != null:
				(lane["marker"] as Node3D).position = lane["target"] # (the node moved: the window follows it)
			else:
				warp.set_target("ledge", lane["target"])
		if not path.is_empty():
			lane["max_up"] = maxf(lane["max_up"], (body.position.y - (path[path.size() - 1] as Vector3).y) / delta)
		lane["max_turn"] = maxf(float(lane.get("max_turn", 0.0)), absf(rad_to_deg(warp.get_last_turn())) / delta)
		path.append(body.position)
		lane["yaws"] = lane.get("yaws", []) + [rad_to_deg(body.global_rotation.y)]
	if frame > int(2.6 * Engine.physics_ticks_per_second):
		_report()
	return false


func _report() -> void:
	var out := {"lanes": []}
	var failures := []
	var plain: Array = lanes[lanes.size() - 1]["path"]
	for lane: Dictionary in lanes:
		var spec: Dictionary = lane["spec"]
		var path: Array = lane["path"]
		var start: Vector3 = lane["start"]
		var back: Basis = (lane["turn"] as Basis).inverse()
		var end: Vector3 = back * ((path[path.size() - 1] as Vector3) - start) # (in the body's starting frame)
		var r := {"lane": spec["name"], "max_rise_speed": snappedf(lane["max_up"], 0.01)}
		# Before the window (the run-up, 0.4 s) as the lane without a target, relative to its start.
		var before := 0.0
		var plain_start: Vector3 = lanes[lanes.size() - 1]["start"]
		for k in mini(int(0.4 * Engine.physics_ticks_per_second), path.size()):
			before = maxf(before, (back * ((path[k] as Vector3) - start) - ((plain[k] as Vector3) - plain_start)).length())
		r["before_window_off_mm"] = snappedf(before * 1000.0, 0.001)
		r["end_ahead_m"] = snappedf(-end.z, 0.001)
		var bad := false
		var facing_lane: bool = spec.has("facing")
		if facing_lane:
			# (milestone 465: the body's facing at the window's end against the target facing, degrees)
			var fo: Variant = lane["facing_off"]
			r["facing_off_deg"] = null if fo == null else snappedf(float(fo), 0.0001)
			# (the turn beyond the clip's, degrees a second)
			r["max_turn_dps"] = snappedf(float(lane.get("max_turn", 0.0)), 0.1)
			bad = fo == null or absf(float(fo)) > 0.01
		if float(spec["height"]) >= 0.0:
			var height := float(spec["height"]) + float(spec.get("rise", 0.0))
			if spec.get("place", true):
				var at_end: Variant = lane["at_end"]
				var miss := 1e9 if at_end == null else ((at_end as Vector3) - (lane["target"] as Vector3)).length()
				r["window_end_miss_mm"] = snappedf(miss * 1000.0, 0.001)
				bad = bad or miss > 0.001
			r["end_height_off_mm"] = snappedf((end.y - height) * 1000.0, 0.001)
			# (a facing turns the rest of the way: only the others end straight ahead of their start)
			bad = bad or absf(end.y - height) > 0.001 or before > 1e-4 or (not facing_lane and absf(end.x) > 0.001)
			if bad:
				failures.append(spec["name"])
		else:
			r["end_height_m"] = snappedf(end.y, 0.001)
			# (a clip that turns: its way in its own frame, whatever its root's turn — and the body turned as the clip)
			var yaw_now := (lane["body"] as Node3D).global_rotation.y
			var end_yaw := rad_to_deg(wrapf(yaw_now - (lane["turn"] as Basis).get_euler().y, -PI, PI))
			r["end_turn_deg"] = snappedf(end_yaw, 0.0001)
			if absf(end.y - CLIP_LEDGE) > 0.001 or absf(-end.z - 1.3) > 0.001 or absf(end.x) > 0.001 \
					or absf(end_yaw + float(spec.get("clip_turn", 0.0))) > 0.01:
				failures.append(spec["name"])
		out["lanes"].append(r)
	out["failures"] = failures
	if not dump_path.is_empty():
		var paths := {}
		for lane: Dictionary in lanes:
			var back: Basis = (lane["turn"] as Basis).inverse()
			var points := []
			var yaws: Array = lane["yaws"]
			var yaw0 := rad_to_deg((lane["turn"] as Basis).get_euler().y)
			for k in (lane["path"] as Array).size():
				var l := back * ((lane["path"][k] as Vector3) - (lane["start"] as Vector3))
				# (milestone 465: to the right, and the turn from the start, degrees left)
				points.append([snappedf(-l.z, 0.0001), snappedf(l.y, 0.0001), snappedf(l.x, 0.0001),
						snappedf(wrapf(float(yaws[k]) - yaw0, -180.0, 180.0), 0.01)])
			paths[lane["spec"]["name"]] = points
		var f := FileAccess.open(dump_path, FileAccess.WRITE)
		f.store_string(JSON.stringify({"ticks": Engine.physics_ticks_per_second, "paths": paths}))
	print("MOTION_WARP_CHECK " + JSON.stringify(out))
	quit(1 if not failures.is_empty() else 0)

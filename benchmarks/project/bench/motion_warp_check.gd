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
## centimetres, the skeleton scaled to a hundredth (a 1.5 m ledge); and a lane without a target (the clip as authored). For each: where the body was at the window's end against its target, where it ended against the top, its
## path before the window against the clip's, and its fastest speed up. One JSON line: MOTION_WARP_CHECK {...}; exit
## code 1 when a lane misses by more than a millimetre or moves before its window otherwise than the clip.
##
##   godot --path benchmarks/project --headless --fixed-fps 30 -s res://bench/motion_warp_check.gd -- --ticks=30
##       [--dump=<file.json>: each lane's path, forward and up from its start, a point a step]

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
	{"name": "no target", "height": -1.0, "ahead": 0.75},
]

var lanes: Array = []
var frame := 0
var clip: Animation
var dump_path := ""


func _clip(p_path := "Root", p_unit := 1.0) -> Animation:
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
			var root := Node3D.new()
			root.name = "Root"
			model.add_child(root)
		var player := AnimationPlayer.new()
		model.add_child(player)
		var lib := AnimationLibrary.new()
		lib.add_animation("climb", lane_clip)
		player.add_animation_library("", lib)
		player.root_motion_track = NodePath(track)
		player.callback_mode_process = AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS
		var warp := FellowMotionWarp3D.new()
		body.add_child(warp)
		warp.animation_player_path = warp.get_path_to(player)
		var start := body.position
		var target := Vector3()
		var turn := Basis(Vector3.UP, body.rotation.y)
		if float(spec["height"]) >= 0.0:
			target = start + turn * Vector3(0, float(spec["height"]) - CONTACT_BELOW, -(float(spec["ahead"]) - CONTACT_SHORT))
			warp.set_target("ledge", target)
		lanes.append({"spec": spec, "body": body, "player": player, "warp": warp, "start": start, "target": target,
				"turn": turn, "path": [], "at_end": null, "max_up": 0.0, "started": false})
		# Where the body was at the window's end (0.9 s): its place after the step that passed it, less the clip's way
		# from 0.9 s to that step's time (after the window, the clip's own).
		warp.window_finished.connect(func(_n: StringName) -> void:
			var t := player.current_animation_position
			var past := clip.position_track_interpolate(0, t) - clip.position_track_interpolate(0, 0.9) # (in metres)
			lanes[i]["at_end"] = body.position - (lanes[i]["turn"] as Basis) * past)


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
			warp.set_target("ledge", lane["target"])
		if not path.is_empty():
			lane["max_up"] = maxf(lane["max_up"], (body.position.y - (path[path.size() - 1] as Vector3).y) / delta)
		path.append(body.position)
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
		if float(spec["height"]) >= 0.0:
			var at_end: Variant = lane["at_end"]
			var miss := 1e9 if at_end == null else ((at_end as Vector3) - (lane["target"] as Vector3)).length()
			var height := float(spec["height"]) + float(spec.get("rise", 0.0))
			r["window_end_miss_mm"] = snappedf(miss * 1000.0, 0.001)
			r["end_height_off_mm"] = snappedf((end.y - height) * 1000.0, 0.001)
			if miss > 0.001 or absf(end.y - height) > 0.001 or before > 1e-4 or absf(end.x) > 0.001:
				failures.append(spec["name"])
		else:
			r["end_height_m"] = snappedf(end.y, 0.001)
			if absf(end.y - CLIP_LEDGE) > 0.001 or absf(-end.z - 1.3) > 0.001:
				failures.append(spec["name"])
		out["lanes"].append(r)
	out["failures"] = failures
	if not dump_path.is_empty():
		var paths := {}
		for lane: Dictionary in lanes:
			var back: Basis = (lane["turn"] as Basis).inverse()
			var points := []
			for q: Vector3 in lane["path"]:
				var l := back * (q - (lane["start"] as Vector3))
				points.append([snappedf(-l.z, 0.0001), snappedf(l.y, 0.0001)])
			paths[lane["spec"]["name"]] = points
		var f := FileAccess.open(dump_path, FileAccess.WRITE)
		f.store_string(JSON.stringify({"ticks": Engine.physics_ticks_per_second, "paths": paths}))
	print("MOTION_WARP_CHECK " + JSON.stringify(out))
	quit(1 if not failures.is_empty() else 0)

extends SceneTree
## FellowEngine milestone 466 check (decision 0620): FellowTraversal3D's vaults with the rooftops' player — where its
## planted hand is against the place on the top the traversal gives it, and its legs against the wall.
##
##   godot --path showcase --headless --fixed-fps 60 -s res://tools/vault_contact_check.gd
##       [-- --heights=0.5,0.7,...] [--depth=0.3] [--speed=4] [--dump=<file.json>]
##       [--vault_clip=<path>: another vault clip — an Animation, or an AnimationLibrary's `vault` (the player's Mixamo
##       library, rooftops_player.gd's MOCAP_DIR) — in place of clip_vault.res]
##       [--vault_plant=<contact>,<release>: the clip's planted hand marked (hands_end, hands_release), seconds]
##
## Lanes, each a CharacterBody3D (the rooftops' capsule, 0.3 m by 1.8 m) running at 4 m/s at a thin wall (0.3 m deep,
## its face 2.5 m ahead), with the rooftops' player's FellowTraversal3D (its settings and clips: the vault
## `clip_vault.res`, keyed in mannequin_anims.py for a 1 m wall) and its model posed by its FellowTraversalPose3D: walls
## of 0.5 to 1.3 m. Each step of a vault, read when the skeleton is updated (the pose as drawn): the left hand against
## the place the traversal gives it on the top (its weight 1 from a quarter of the vault to about a half: the hand
## planted); the feet, knees, toes and hips inside the wall's block; the hips' speed. For each lane: where the vault
## started from the wall's face; over the planted steps the hand from its place, above it and short of it (along the
## way in), at most and at least; how deep a leg went into the wall; the hips' fastest speed and change of speed; the
## capsule's feet over the top. And the clip itself: its left hand over its root where mannequin_anims.py's keys aim it
## at the top (at 0.12 and 0.27 s). One JSON line: VAULT_CONTACT {...}; --dump: each lane's steps (the hand, its place,
## the hips and the capsule's feet, forward from the wall's face and up).

const KIND_NAMES := ["none", "step", "low", "high", "vault", "too_high", "blocked"]
## The clip's keys for its left hand on the top (mannequin_anims.py's clip_vault: its IK aimed 0.03 m over its 1 m
## wall): the time, and how far over the root it is aimed.
const AIMS := [[0.12, 1.0 - 0.32 + 0.03], [0.27, 1.0 - 0.62 + 0.03]]

var heights: Array = [0.5, 0.7, 0.9, 1.0, 1.1, 1.3]
var depth := 0.3
var speed := 4.0
var dump_path := ""
var vault_clip_path := ""
var vault_plant := PackedFloat64Array()
var lanes: Array = []
var frame := 0
var rest: Array = []
var parents: PackedInt32Array = []
var bone_index := {}
var skeleton_in_body := Transform3D()
var controller: GDScript
var clip_reach := []


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--heights="):
			heights = Array(a.get_slice("=", 1).split(",")).map(func(x): return float(x))
		elif a.begins_with("--depth="):
			depth = float(a.get_slice("=", 1))
		elif a.begins_with("--speed="):
			speed = float(a.get_slice("=", 1))
		elif a.begins_with("--dump="):
			dump_path = a.get_slice("=", 1)
		elif a.begins_with("--vault_clip="):
			vault_clip_path = a.get_slice("=", 1)
		elif a.begins_with("--vault_plant="):
			vault_plant = PackedFloat64Array(Array(a.get_slice("=", 1).split(",")).map(func(x): return float(x)))
	var player: Node = (load("res://rooftops/player.tscn") as PackedScene).instantiate()
	var sk: Skeleton3D = player.find_child("Skeleton3D", true, false)
	var n: Node = sk
	while n != player:
		skeleton_in_body = (n as Node3D).transform * skeleton_in_body
		n = n.get_parent()
	for b in sk.get_bone_count():
		rest.append(sk.get_bone_rest(b))
		parents.append(sk.get_bone_parent(b))
		bone_index[sk.get_bone_name(b)] = b
	var model: Node3D = player.get_node("Model").duplicate()
	for m in ["FootLock", "FootPlacement", "HeadLook"]:
		var x := model.find_child(m, true, false)
		if x:
			x.get_parent().remove_child(x)
			x.free()
	var traversal: FellowTraversal3D = player.get_node("Traversal").duplicate()
	player.free()
	if not vault_clip_path.is_empty():
		var res := load(vault_clip_path)
		traversal.vault_clip = (res as AnimationLibrary).get_animation(&"vault") if res is AnimationLibrary else res
	# The clip's own reach: its left hand over its root (where the clip has them, in the body's frame; the rooftops' own
	# clip only).
	var vclip: Animation = traversal.vault_clip
	if vault_plant.size() == 2:
		vclip.add_marker(&"hands_end", vault_plant[0])
		vclip.add_marker(&"hands_release", vault_plant[1])
	var rt := vclip.find_track(NodePath("Mannequin/Skeleton3D:Root"), Animation.TYPE_POSITION_3D)
	for aim: Array in (AIMS if vault_clip_path.is_empty() else []):
		var t: float = aim[0]
		var hand := skeleton_in_body * _clip_hand(vclip, t)
		var first := vclip.position_track_interpolate(rt, 0.0) if rt >= 0 else Vector3()
		var root := skeleton_in_body * first
		var root_rise := (vclip.position_track_interpolate(rt, t) - first).y if rt >= 0 else 0.0
		clip_reach.append({"time_s": t, "root_rise_m": snappedf(root_rise, 0.001),
				"hand_over_root_m": snappedf(hand.y - root.y, 0.001),
				"aimed_over_root_m": snappedf(float(aim[1]), 0.001)})
	controller = GDScript.new()
	controller.source_code = """extends CharacterBody3D
var traversal
var running := true
var speed := 4.0

func _physics_process(delta: float) -> void:
	if traversal.is_active():
		return
	if not is_on_floor():
		velocity.y -= 9.8 * delta
	var v := Vector3(0, 0, -speed) if running else Vector3()
	velocity.x = v.x
	velocity.z = v.z
	traversal.set_intent(v)
	move_and_slide()
"""
	controller.reload()
	var root3d := Node3D.new()
	get_root().add_child(root3d)
	_box(root3d, Vector3(heights.size() * 3.0, -0.5, -3.0), Vector3(heights.size() * 6.0 + 8.0, 1.0, 14.0))
	for i in heights.size():
		var h: float = heights[i]
		var x := i * 6.0
		_box(root3d, Vector3(x, h * 0.5, -2.5 - depth * 0.5), Vector3(2.0, h, depth)) # (its face at z = -2.5)
		var body := CharacterBody3D.new()
		body.set_script(controller)
		body.position = Vector3(x, 0.0, 0.0)
		var cs := CollisionShape3D.new()
		var cap := CapsuleShape3D.new()
		cap.radius = 0.3
		cap.height = 1.8
		cs.shape = cap
		cs.position = Vector3(0, 0.9, 0)
		body.add_child(cs)
		var t: FellowTraversal3D = traversal.duplicate()
		t.name = "Traversal"
		body.add_child(t)
		var m: Node3D = model.duplicate()
		body.add_child(m)
		root3d.add_child(body)
		body.set("traversal", t)
		body.set("speed", speed)
		var skel: Skeleton3D = m.find_child("Skeleton3D", true, false)
		var lane := {"height": h, "body": body, "traversal": t, "kind": "", "steps": {}, "top": -1e9, "inside": 0.0,
				"done": false}
		t.mantle_started.connect(func(kind: int, _l: Dictionary) -> void:
			lane["kind"] = KIND_NAMES[kind]
			lane["start_frame"] = frame
			lane["start_from_face"] = 2.5 + body.global_position.z)
		t.mantle_finished.connect(func(_k: int) -> void:
			lane["done"] = true
			lane["frames"] = frame - int(lane.get("start_frame", frame)))
		var hand_bone: int = bone_index["LeftHand"]
		var hips_bone: int = bone_index["Hips"]
		var legs: Array = ["LeftFoot", "RightFoot", "LeftLowerLeg", "RightLowerLeg", "LeftToes", "RightToes",
				"Hips"].map(func(nm): return bone_index[nm])
		skel.skeleton_updated.connect(func() -> void:
			var steps: Dictionary = lane["steps"]
			if not t.is_active() or not steps.has(frame):
				return
			var st: Dictionary = steps[frame] # (the last update in a step: the pose after it)
			st["hand"] = skel.global_transform * skel.get_bone_global_pose(hand_bone).origin
			st["hips"] = skel.global_transform * skel.get_bone_global_pose(hips_bone).origin
			for b: int in legs:
				var q := skel.global_transform * skel.get_bone_global_pose(b).origin
				var ahead := -q.z - 2.5
				if ahead > 0.0 and ahead < depth and q.y < h:
					lane["inside"] = maxf(float(lane["inside"]), h - q.y))
		lanes.append(lane)
	model.free()
	traversal.free()


func _box(p_parent: Node3D, p_pos: Vector3, p_size: Vector3) -> void:
	var sb := StaticBody3D.new()
	sb.position = p_pos
	var cs := CollisionShape3D.new()
	var bs := BoxShape3D.new()
	bs.size = p_size
	cs.shape = bs
	sb.add_child(cs)
	p_parent.add_child(sb)


# The clip's left hand at p_time in the skeleton's space, its root's motion since its start taken out (as the pose).
func _clip_hand(p_clip: Animation, p_time: float) -> Vector3:
	var local := rest.duplicate()
	var root_now := Vector3()
	var root_first := Vector3()
	for i in p_clip.get_track_count():
		var path := p_clip.track_get_path(i)
		var b: int = bone_index.get(path.get_concatenated_subnames(), -1)
		if b < 0:
			continue
		var x: Transform3D = local[b]
		match p_clip.track_get_type(i):
			Animation.TYPE_POSITION_3D:
				x.origin = p_clip.position_track_interpolate(i, p_time)
				if path.get_concatenated_subnames() == "Root":
					root_now = x.origin
					root_first = p_clip.position_track_interpolate(i, 0.0)
			Animation.TYPE_ROTATION_3D:
				x.basis = Basis(p_clip.rotation_track_interpolate(i, p_time))
		local[b] = x
	var glob: Array = []
	glob.resize(local.size())
	for b in local.size():
		glob[b] = local[b] if parents[b] < 0 else (glob[parents[b]] as Transform3D) * (local[b] as Transform3D)
	return (glob[bone_index["LeftHand"]] as Transform3D).origin - (root_now - root_first)


func _physics_process(_delta: float) -> bool:
	frame += 1
	for lane: Dictionary in lanes:
		var t: FellowTraversal3D = lane["traversal"]
		var body: CharacterBody3D = lane["body"]
		if not t.is_active():
			continue
		lane["top"] = maxf(float(lane["top"]), body.global_position.y)
		var d: Dictionary = t.get_pose_targets()
		(lane["steps"] as Dictionary)[frame] = {"progress": float(d["progress"]), "hold": d["hand_left"],
				"weight": (d["hand_weights"] as Vector2).x, "feet": body.global_position}
	if frame == 300:
		_report()
	return false


func _report() -> void:
	var out := {"depth": depth, "speed": speed, "clip_reach": clip_reach, "lanes": []}
	var dump := {}
	var dt := 1.0 / Engine.physics_ticks_per_second
	for lane: Dictionary in lanes:
		var h: float = lane["height"]
		var r := {"height": h, "kind": lane["kind"], "done": lane["done"]}
		r["start_from_face_m"] = null
		if lane.has("start_from_face"):
			r["start_from_face_m"] = snappedf(float(lane["start_from_face"]), 0.001)
		r["vault_s"] = snappedf(float(lane.get("frames", 0)) * dt, 0.001)
		r["feet_over_top_m"] = snappedf(float(lane["top"]) - h, 0.001) if lane["done"] else null
		r["legs_in_wall_mm"] = snappedf(float(lane["inside"]) * 1000.0, 0.1)
		var keys: Array = (lane["steps"] as Dictionary).keys()
		keys.sort()
		var rows := []
		var planted := []
		var vmax := 0.0
		var amax := 0.0
		var prev: Variant = null
		var v_prev: Variant = null
		for k: int in keys:
			var st: Dictionary = lane["steps"][k]
			if not st.has("hand"):
				continue
			var hand: Vector3 = st["hand"]
			var hold: Vector3 = st["hold"]
			var hips: Vector3 = st["hips"]
			var feet: Vector3 = st["feet"]
			var row := {"progress": snappedf(float(st["progress"]), 0.001),
					"weight": snappedf(float(st["weight"]), 0.001),
					"hand_from_hold_mm": snappedf((hand - hold).length() * 1000.0, 0.1),
					"hand_over_hold_mm": snappedf((hand.y - hold.y) * 1000.0, 0.1),
					"hand_short_mm": snappedf((hand.z - hold.z) * 1000.0, 0.1),
					"hand": [snappedf(-hand.z - 2.5, 0.001), snappedf(hand.y, 0.001)],
					"hold": [snappedf(-hold.z - 2.5, 0.001), snappedf(hold.y, 0.001)],
					"hips": [snappedf(-hips.z - 2.5, 0.001), snappedf(hips.y, 0.001)],
					"feet": [snappedf(-feet.z - 2.5, 0.001), snappedf(feet.y, 0.001)]}
			rows.append(row)
			if float(st["weight"]) >= 0.999:
				planted.append(row)
			if prev != null:
				var v: Vector3 = (hips - (prev as Vector3)) / dt
				vmax = maxf(vmax, v.length())
				if v_prev != null:
					amax = maxf(amax, (v - (v_prev as Vector3)).length() / dt)
				v_prev = v
			prev = hips
		r["hips_max_speed_mps"] = snappedf(vmax, 0.01)
		r["hips_max_accel_mps2"] = snappedf(amax, 0.1)
		if not planted.is_empty():
			r["planted_steps"] = planted.size()
			for key in ["hand_from_hold_mm", "hand_over_hold_mm", "hand_short_mm"]:
				var vals: Array = planted.map(func(row): return float(row[key]))
				r[key + "_min"] = vals.min()
				r[key + "_max"] = vals.max()
		dump[str(h)] = rows
		out["lanes"].append(r)
	if not dump_path.is_empty():
		var f := FileAccess.open(dump_path, FileAccess.WRITE)
		f.store_string(JSON.stringify({"depth": depth, "speed": speed, "lanes": dump}))
	print("VAULT_CONTACT " + JSON.stringify(out))
	quit()

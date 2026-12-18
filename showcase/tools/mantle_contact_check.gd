extends SceneTree
## Milestone 458 (decision 0616): FellowTraversal3D's mantles with the rooftops' clips, their hands' contact with the
## edge marked on them (`hands_end`) — where the clip puts the hands at that moment against the edge's holds.
##
##   godot --path showcase --headless --fixed-fps 60 -s res://tools/mantle_contact_check.gd [-- --windows=0]
##       [--heights=0.9,1.5,...] [--dump=<file.json>]
##   godot --path showcase --fixed-fps 60 --resolution 320x240 -s res://tools/mantle_contact_check.gd \
##       -- --pictures=<dir>
##       [--shot=360x480]   (each lane's mannequin, posed by the rooftops' FellowTraversalPose3D, from the side at its
##       contact: <dir>/contact_<height>.png)
##   ... -- --film=<dir> (milestone 461): each lane's mantle filmed from the same camera, every frame from its start
##       to a third of a second after its end (<dir>/<height>/f%04d.png); the pose's own blends off (no fade from the
##       mannequin's rest pose)
##
## Lanes, each a CharacterBody3D (the rooftops' capsule, 0.3 m by 1.8 m) running at 3 m/s at a wall 2.5 m ahead, its
## FellowTraversal3D given the rooftops' mantle clips (`clip_mantle_low.res`, `clip_mantle_high.res`, root bone `Root`):
## walls of 0.9 to 2.3 m. At the clip's contact (its `hands_end` marker; with --windows=0 the markers taken off, the
## rise scaled over the whole clip as before milestone 458, the contact at the same time), the clip's hands — the
## mannequin's skeleton (`rooftops/player.tscn`) posed by the clip as FellowTraversalPose3D poses it, the root's motion
## taken out, where the body is — against the holds the traversal gives the hands (between the samples either side of
## the contact). For each: the hands over the holds (up), short of them (towards the wall), the distance; the body's
## fastest rise, and up to the contact (the jump); the mantle's time; where it ended against the top. A ledge lower than
## the clip's pull-up after its contact (the high clip's 1.59 m, the low's 0.94 m) is "clamped": the feet would have to
## start under the ground, and the hands come to the contact higher than the edge. One JSON line: MANTLE_CONTACT {...};
## exit code 1 when a lane did not mantle, or (with the windows) its hands at the contact are more than 5 cm from the
## holds' height where it is not clamped.

const CLIPS := {"low": "res://rooftops/character/clip_mantle_low.res", "high": "res://rooftops/character/clip_mantle_high.res"}
const KIND_NAMES := ["none", "step", "low", "high", "vault", "too_high", "blocked"]
## The hands' contact as mannequin_anims.py keys it (their IK onto the edge), for clips without the marker.
const CONTACT_AUTHORED := {"low": 0.14, "high": 0.24}

var heights: Array = [0.9, 1.1, 1.25, 1.5, 1.7, 1.85, 2.0, 2.15, 2.3]
var windows := true
var dump_path := ""
var lanes: Array = []
var frame := 0
var rest: Array = [] # the mannequin's bones' rests (local), their parents
var parents: PackedInt32Array = []
var bone_index := {}
var contacts := {} # the clips' contact times (s)
var clips := {} # (held: a resource no longer referred to is loaded again from its file, without the markers set here)
var skeleton_in_body := Transform3D() # the skeleton's place in the player (its model turned to face -Z)
var controller: GDScript
var pictures := ""
var film := false
var shot := Vector2i(360, 480)
var lanes_pictures := {}
var model: Node3D # (pictures: the rooftops' player's model, posed by its FellowTraversalPose3D alone)


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		if a == "--windows=0":
			windows = false
		elif a.begins_with("--heights="):
			heights = Array(a.get_slice("=", 1).split(",")).map(func(x): return float(x))
		elif a.begins_with("--dump="):
			dump_path = a.get_slice("=", 1)
		elif a.begins_with("--pictures="):
			pictures = a.get_slice("=", 1)
		elif a.begins_with("--film="):
			pictures = a.get_slice("=", 1)
			film = true
		elif a.begins_with("--shot="):
			shot = Vector2i(int(a.get_slice("=", 1).get_slice("x", 0)), int(a.get_slice("=", 1).get_slice("x", 1)))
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
	if not pictures.is_empty():
		model = player.get_node("Model").duplicate()
		for m in ["FootLock", "FootPlacement", "HeadLook"]:
			var x := model.find_child(m, true, false)
			if x:
				x.get_parent().remove_child(x)
				x.free()
		var pose := model.find_child("TraversalPose", true, false)
		if film and pose:
			pose.set("clip_blend", 0.0) # (filmed from the mantle's start: no fade in from the rest pose)
			pose.set("blend_time", 0.0)
	player.free()
	for k in CLIPS:
		var clip: Animation = load(CLIPS[k])
		clips[k] = clip
		contacts[k] = clip.get_marker_time(&"hands_end") if clip.has_marker(&"hands_end") else CONTACT_AUTHORED[k]
		if not windows:
			for m in clip.get_marker_names():
				clip.remove_marker(m)
		elif not clip.has_marker(&"hands_end"):
			clip.add_marker(&"hands_end", contacts[k]) # (a clip saved before milestone 458)
	controller = GDScript.new()
	controller.source_code = """extends CharacterBody3D
var traversal
var running := true

func _physics_process(delta: float) -> void:
	if traversal.is_active():
		return
	if not is_on_floor():
		velocity.y -= 9.8 * delta
	var v := Vector3(0, 0, -3.0) if running else Vector3()
	velocity.x = v.x
	velocity.z = v.z
	traversal.set_intent(v)
	move_and_slide()
"""
	controller.reload()
	var root3d := Node3D.new()
	get_root().add_child(root3d)
	if not pictures.is_empty():
		DirAccess.make_dir_recursive_absolute(pictures)
		var env := WorldEnvironment.new()
		var e := Environment.new()
		e.background_mode = Environment.BG_COLOR
		e.background_color = Color(0.62, 0.7, 0.8)
		e.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
		e.ambient_light_color = Color(0.65, 0.66, 0.7)
		e.ambient_light_energy = 0.7
		env.environment = e
		root3d.add_child(env)
		var sun := DirectionalLight3D.new()
		sun.rotation_degrees = Vector3(-40, 60, 0)
		root3d.add_child(sun)
	_box(root3d, Vector3(heights.size() * 3.0, -0.5, -3.0), Vector3(heights.size() * 6.0 + 8.0, 1.0, 14.0))
	for i in heights.size():
		var h: float = heights[i]
		var x := i * 6.0
		_box(root3d, Vector3(x, h * 0.5, -3.5), Vector3(2.0, h, 2.0)) # (its face at z = -2.5)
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
		var t := FellowTraversal3D.new()
		t.low_clip = clips["low"]
		t.high_clip = clips["high"]
		t.clip_root_bone = &"Root"
		body.add_child(t)
		root3d.add_child(body)
		body.set("traversal", t)
		if model:
			body.add_child(model.duplicate())
			var vp := SubViewport.new()
			vp.size = shot
			vp.render_target_update_mode = SubViewport.UPDATE_DISABLED
			var cam := Camera3D.new()
			cam.fov = 40.0
			vp.add_child(cam)
			root3d.add_child(vp)
			if film: # (the whole body over the top in view)
				cam.fov = 46.0
				cam.look_at_from_position(Vector3(x + 4.6, 0.5 * h + 0.85, -2.3), Vector3(x, 0.5 * h + 0.75, -2.6))
			else:
				cam.look_at_from_position(Vector3(x + 3.4, 0.55 * h + 0.55, -2.1), Vector3(x, 0.55 * h + 0.4, -2.45))
			lanes_pictures[i] = {"viewport": vp, "state": 0}
		var lane := {"height": h, "body": body, "traversal": t, "kind": "", "samples": [], "path": [], "done": false}
		t.mantle_started.connect(func(kind: int, _l: Dictionary) -> void:
			lane["kind"] = KIND_NAMES[kind]
			lane["start_frame"] = frame
			lane["start_z"] = -body.global_position.z
			if film and lanes_pictures.has(i):
				(lanes_pictures[i]["viewport"] as SubViewport).render_target_update_mode = SubViewport.UPDATE_ALWAYS
				lanes_pictures[i]["state"] = 10 # (filming: the first image is the frame after)
				lanes_pictures[i]["shot"] = 0
				DirAccess.make_dir_recursive_absolute(pictures.path_join("%.2f" % h)))
		t.mantle_finished.connect(func(_k: int) -> void:
			lane["done"] = true
			lane["mantle_frames"] = frame - int(lane.get("start_frame", frame))
			if film and lanes_pictures.has(i):
				lanes_pictures[i]["until"] = frame + 20
			body.set("running", false))
		lanes.append(lane)


func _box(p_parent: Node3D, p_pos: Vector3, p_size: Vector3) -> void:
	var sb := StaticBody3D.new()
	sb.position = p_pos
	var cs := CollisionShape3D.new()
	var bs := BoxShape3D.new()
	bs.size = p_size
	cs.shape = bs
	sb.add_child(cs)
	if not pictures.is_empty():
		var mi := MeshInstance3D.new()
		var bm := BoxMesh.new()
		bm.size = p_size
		mi.mesh = bm
		var mat := StandardMaterial3D.new()
		mat.albedo_color = Color(0.72, 0.62, 0.5)
		mi.material_override = mat
		sb.add_child(mi)
	p_parent.add_child(sb)


# The clip's bones at p_time in the skeleton's space, its root's motion since its start taken out (as the pose node).
func _hands(p_clip: Animation, p_time: float) -> Vector3:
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
	var mid := ((glob[bone_index["LeftHand"]] as Transform3D).origin + (glob[bone_index["RightHand"]] as Transform3D).origin) * 0.5
	return mid - (root_now - root_first)


func _physics_process(_delta: float) -> bool:
	frame += 1
	for lane: Dictionary in lanes:
		var t: FellowTraversal3D = lane["traversal"]
		var body: CharacterBody3D = lane["body"]
		(lane["path"] as Array).append([frame, body.global_position.y])
		if not t.is_active():
			continue
		var d: Dictionary = t.get_pose_targets()
		var clip: Animation = d.get("clip")
		if clip == null:
			continue
		# (the skeleton where the rooftops' is in its body, turned with it)
		var hand: Vector3 = body.global_transform * skeleton_in_body * _hands(clip, float(d["clip_time"]))
		var hold: Vector3 = ((d["hand_left"] as Vector3) + (d["hand_right"] as Vector3)) * 0.5
		(lane["samples"] as Array).append([float(d["clip_time"]), hand, hold, d["inward"], clip.resource_path, body.global_position.y])
		var li := lanes.find(lane)
		if not film and lanes_pictures.has(li) and lanes_pictures[li]["state"] == 0:
			var key := "high" if clip.resource_path.contains("high") else "low"
			if float(d["clip_time"]) >= float(contacts[key]):
				(lanes_pictures[li]["viewport"] as SubViewport).render_target_update_mode = SubViewport.UPDATE_ONCE
				lanes_pictures[li]["state"] = 1
	if frame == 360:
		_report()
	return false


func _process(_delta: float) -> bool:
	# (a lane's view drawn at the end of the frame it reached its contact in: saved the frame after)
	for li in lanes_pictures:
		var e: Dictionary = lanes_pictures[li]
		if e["state"] == 10:
			e["state"] = 11
		elif e["state"] == 11:
			var vp: SubViewport = e["viewport"]
			vp.get_texture().get_image().save_png(pictures.path_join("%.2f/f%04d.png" % [float(lanes[li]["height"]), int(e["shot"])]))
			e["shot"] = int(e["shot"]) + 1
			if e.has("until") and frame >= int(e["until"]):
				vp.render_target_update_mode = SubViewport.UPDATE_DISABLED
				e["state"] = 3
		elif e["state"] == 1:
			e["state"] = 2
		elif e["state"] == 2:
			var img := (e["viewport"] as SubViewport).get_texture().get_image()
			img.save_png(pictures.path_join("contact_%.2f.png" % float(lanes[li]["height"])))
			e["state"] = 3
	return false


func _report() -> void:
	var out := {"windows": windows, "contacts": contacts, "lanes": []}
	var failures := []
	var dump := {}
	for lane: Dictionary in lanes:
		var r := {"height": lane["height"], "kind": lane["kind"]}
		var samples: Array = lane["samples"]
		var body: CharacterBody3D = lane["body"]
		r["end_height_off_mm"] = snappedf((body.global_position.y - float(lane["height"])) * 1000.0, 0.1)
		r["end_past_edge_m"] = snappedf(-body.global_position.z - 2.5, 0.001) # (the face at z = -2.5)
		r["start_from_edge_m"] = snappedf(float(lane.get("start_z", 0.0)) - 2.5, 0.001) if lane.has("start_z") else null
		if samples.is_empty() or not lane["done"]:
			failures.append(lane["height"])
			out["lanes"].append(r)
			continue
		var key := "high" if String(samples[0][4]).contains("high") else "low"
		var tc: float = contacts[key]
		r["clip"] = key
		var clip: Animation = clips[key]
		var rt := clip.find_track(NodePath("Mannequin/Skeleton3D:Root"), Animation.TYPE_POSITION_3D)
		var pull := clip.position_track_interpolate(rt, clip.length).y - clip.position_track_interpolate(rt, tc).y
		r["clamped"] = float(lane["height"]) < pull
		for k in range(1, samples.size()):
			var a: Array = samples[k - 1]
			var b: Array = samples[k]
			if float(a[0]) <= tc and float(b[0]) >= tc:
				var u := 0.0 if float(b[0]) - float(a[0]) < 1e-6 else (tc - float(a[0])) / (float(b[0]) - float(a[0]))
				var hand: Vector3 = (a[1] as Vector3).lerp(b[1], u)
				var hold: Vector3 = (a[2] as Vector3).lerp(b[2], u)
				var inward: Vector3 = a[3]
				var off := hand - hold
				r["hands_over_hold_mm"] = snappedf(off.y * 1000.0, 0.1)
				r["hands_short_of_hold_mm"] = snappedf(-off.dot(inward) * 1000.0, 0.1)
				r["hands_to_hold_mm"] = snappedf(off.length() * 1000.0, 0.1)
				break
		# The body's fastest rise (its path, a step apart).
		var path: Array = lane["path"]
		var peak := 0.0
		for k in range(1, path.size()):
			peak = maxf(peak, (float(path[k][1]) - float(path[k - 1][1])) * Engine.physics_ticks_per_second)
		r["peak_rise_mps"] = snappedf(peak, 0.01)
		r["mantle_s"] = snappedf(float(lane.get("mantle_frames", 0)) / Engine.physics_ticks_per_second, 0.001)
		# (milestone 459: the fastest rise up to the contact — the jump — on its own)
		var jump := 0.0
		for k in range(1, samples.size()):
			if float(samples[k][0]) <= tc:
				jump = maxf(jump, (float(samples[k][5]) - float(samples[k - 1][5])) * Engine.physics_ticks_per_second)
		r["jump_rise_mps"] = snappedf(jump, 0.01)
		dump[str(lane["height"])] = path
		if windows and (not r.has("hands_over_hold_mm") or (absf(float(r["hands_over_hold_mm"])) > 50.0 and not r["clamped"])):
			failures.append(lane["height"])
		out["lanes"].append(r)
	out["failures"] = failures
	if not dump_path.is_empty():
		var f := FileAccess.open(dump_path, FileAccess.WRITE)
		f.store_string(JSON.stringify(dump))
	print("MANTLE_CONTACT " + JSON.stringify(out))
	if model:
		model.free()
	quit(1 if not failures.is_empty() else 0)

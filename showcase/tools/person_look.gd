extends SceneTree
## Milestone 232: a MakeHuman person (showcase/people/*.glb) worn over the rooftops' mannequin (FellowPerson.dress),
## playing one of its clips on a plain ground under a sun and a lamp; frames saved from a camera at its front, side or
## face, or the whole cast in a row.
##
##   godot --path showcase -s res://tools/person_look.gd -- --person=giulia [--clip=walk] [--view=front|side|face|hair|cast]
##       [--seconds=2] [--every=30] --out=<dir>
##   --mannequin=1: the mannequin's own mesh too (the person moved 1 m aside), to compare the poses.
##   --look=1: the eyes following a target circling before the face (with --view=face); --mood=happy[:weight]: an
##   expression held (the built-in ones and "pain"). --sheen=0: the clothes without their sheen (milestone 241).
##   --skin=0: the skin without its regions' maps (milestone 243). --light=key: a low sun, a light behind, a dim ambient.
##   --strands=1: the hair's strands over its cards (milestone 244, off by default); --flow=0: the hair's highlights
##   without its flow map. --strands=2 (milestone 286): the strands drawn by the strand rasterizer, not as ribbons;
##   --strand_sim=0: the strands in their traced shape, not simulated. On a slow renderer (lavapipe) give Godot
##   `--fixed-fps 60` before -s: each frame then advances 1/60 s — at the renderer's own pace the clouds' shadows moved
##   tens of metres between frames (a face lit in one picture, shaded in the next) and the clip left the hair behind.
##   --parts=0: the small parts (eyes, brows, lashes, teeth, tongue) as before milestone 247.
##   --view=hair (milestone 261): the head from behind and above, three-quarters. --clump=<0-1>, --frizz=<m> (milestone
##   330): the strands' locks and stray waves (FellowHair3D.clump, frizz).
##   --skirt=0 (milestone 290): Giulia's gown with its own weights (as trousers); --skirt_set=leg_top:<share>,
##   leg_hem:<share>,band:<m>,shin:<share>,drape:<share>: FellowPerson's skirt and drape weights.
##   --relief=0: the skin without its baked occlusion and micro-relief (milestone 249); --dist=<m>: the face view's
##   distance (0.62).

var _out := "user://person_look"
var _person := "giulia"
var _clip := "walk"
var _view := "front"
var _seconds := 2.0
var _every := 30
var _mannequin := false
var _global := false
var _raw := false
var _talk := false # --talk=1 (milestone 234): the person's face talking
var _face := {} # --face=jawOpen:1,mouthSmileLeft:0.8 (milestone 234): blend shapes set on the person
var _look := false # --look=1 (milestone 235): a target circling before the face, the eyes following it
var _mood := "" # --mood=happy[:0.8] (milestone 235): an expression held on the face
var _target: Node3D
var _hide := "" # --hide=<name>: the person's meshes whose name has it hidden (what pokes through what)
var _face_dist := 0.62 # --dist=<m> (milestone 249): the face view's distance
var _light := "" # --light=key (milestone 243): a low sun from the side, a light behind (rim, the ears), a dim ambient
const CAST := ["giulia", "marco", "rosa", "aldo", "amara", "kenji"]


func _init() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			_out = a.get_slice("=", 1)
		elif a.begins_with("--person="):
			_person = a.get_slice("=", 1)
		elif a.begins_with("--clip="):
			_clip = a.get_slice("=", 1)
		elif a.begins_with("--view="):
			_view = a.get_slice("=", 1)
		elif a.begins_with("--seconds="):
			_seconds = float(a.get_slice("=", 1))
		elif a.begins_with("--every="):
			_every = maxi(1, int(a.get_slice("=", 1)))
		elif a == "--mannequin=1":
			_mannequin = true
		elif a == "--global=1":
			_global = true
		elif a == "--talk=1":
			_talk = true
		elif a == "--look=1":
			_look = true
		elif a.begins_with("--hide="):
			_hide = a.get_slice("=", 1)
		elif a.begins_with("--hair="):
			FellowPerson.hair_mode = int(a.get_slice("=", 1))
		elif a == "--sheen=0":
			FellowPerson.cloth_sheen = false
		elif a == "--skin=0":
			FellowPerson.skin_maps = false
		elif a == "--strands=0":
			FellowPerson.strand_hair = false
		elif a == "--strands=1":
			FellowPerson.strand_hair = true
		elif a == "--strand_sim=0":
			FellowPerson.strand_simulated = false
		elif a == "--strands=2":
			FellowPerson.strand_hair = true
			FellowPerson.strand_rasterized = true
		elif a.begins_with("--clump="):
			FellowPerson.strand_clump = float(a.get_slice("=", 1))
		elif a.begins_with("--frizz="):
			FellowPerson.strand_frizz = float(a.get_slice("=", 1))
		elif a == "--parts=0":
			FellowPerson.parts_lod = false
		elif a == "--relief=0":
			FellowPerson.skin_relief = false
		elif a.begins_with("--dist="):
			_face_dist = float(a.get_slice("=", 1))
		elif a == "--flow=0":
			FellowPerson.hair_flow = false
		elif a == "--skirt=0":
			FellowPerson.skirt_weights = false
		elif a.begins_with("--skirt_set="):
			# (milestone 290: --skirt_set=leg_top:0.35,leg_hem:0.85,band:0.08,shin:0.25,drape:0.5)
			for pair in a.get_slice("=", 1).split(","):
				var key := pair.get_slice(":", 0)
				var val := float(pair.get_slice(":", 1))
				match key:
					"leg_top": FellowPerson.skirt_leg_top = val
					"leg_hem": FellowPerson.skirt_leg_hem = val
					"band": FellowPerson.skirt_band = val
					"shin": FellowPerson.skirt_shin = val
					"drape": FellowPerson.drape_body = val
		elif a.begins_with("--light="):
			_light = a.get_slice("=", 1)
		elif a.begins_with("--mood="):
			_mood = a.get_slice("=", 1)
		elif a.begins_with("--face="):
			for pair in a.get_slice("=", 1).split(","):
				_face[pair.get_slice(":", 0)] = float(pair.get_slice(":", 1))
		elif a == "--raw=1":
			_raw = true # the glTF scene as it is, at rest, beside the dressed mannequin
	DirAccess.make_dir_recursive_absolute(_out)
	_run.call_deferred()


func _npc(p_name: String, p_at: Vector3) -> Node3D:
	var npc := (load("res://rooftops/npc.tscn") as PackedScene).instantiate() as Node3D
	root.add_child(npc)
	npc.position = p_at
	var pskel := FellowPerson.dress(npc, load("res://people/%s.glb" % p_name) as PackedScene)
	if pskel and _global:
		(pskel.get_parent() as RetargetModifier3D).use_global_pose = true
	if pskel == null:
		push_error("person_look: %s not dressed" % p_name)
	if pskel and not _face.is_empty():
		for mi in pskel.find_children("*", "MeshInstance3D", true, false):
			for k in _face:
				var bi := (mi as MeshInstance3D).find_blend_shape_by_name(k)
				if bi >= 0:
					(mi as MeshInstance3D).set_blend_shape_value(bi, _face[k])
	if pskel and _talk and pskel.get_node_or_null(^"Face"):
		pskel.get_node(^"Face").set("talking", true)
	if pskel and _hide != "":
		for mi in pskel.find_children("*", "MeshInstance3D", true, false):
			if String(mi.name).contains(_hide):
				(mi as MeshInstance3D).visible = false
	if pskel and _mood != "" and pskel.get_node_or_null(^"Face"):
		pskel.get_node(^"Face").call("set_expression", _mood.get_slice(":", 0), float(_mood.get_slice(":", 1)) if _mood.contains(":") else 1.0, 0.0)
	if pskel and _look and pskel.get_node_or_null(^"Face"):
		if _target == null:
			_target = Node3D.new()
			root.add_child(_target)
		var f := pskel.get_node(^"Face")
		f.set("look_target_path", f.get_path_to(_target))
	if pskel and _mannequin:
		for c in (npc.find_child("Skeleton3D", true, false) as Skeleton3D).get_children():
			if c is MeshInstance3D:
				(c as MeshInstance3D).visible = true
		pskel.position.x += 1.0
	if _raw:
		var raw := (load("res://people/%s.glb" % p_name) as PackedScene).instantiate() as Node3D
		root.add_child(raw)
		raw.position = p_at + Vector3(-1.0, 0, 0)
	var ap := npc.get_node_or_null("AnimationPlayer") as AnimationPlayer
	if ap and ap.has_animation(_clip):
		ap.play(_clip)
	return npc


func _run() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.55, 0.62, 0.7)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.55, 0.57, 0.6)
	env.ambient_light_energy = 1.0
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	var we := WorldEnvironment.new()
	we.environment = env
	root.add_child(we)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-40, 25, 0)
	sun.light_energy = 2.2
	sun.shadow_enabled = true
	root.add_child(sun)
	if _light == "key":
		env.ambient_light_energy = 0.35
		sun.rotation_degrees = Vector3(-22, 50, 0)
		sun.light_energy = 3.0
		var back := DirectionalLight3D.new()
		back.rotation_degrees = Vector3(-12, 200, 0)
		back.light_energy = 2.0
		back.shadow_enabled = true
		root.add_child(back)
	var ground := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(30, 30)
	ground.mesh = pm
	var gm := StandardMaterial3D.new()
	gm.albedo_color = Color(0.62, 0.6, 0.56)
	ground.material_override = gm
	root.add_child(ground)
	var cam := Camera3D.new()
	cam.fov = 40.0
	root.add_child(cam)
	var npcs: Array[Node3D] = []
	if _view == "cast":
		for i in CAST.size():
			npcs.append(_npc(CAST[i], Vector3((i - (CAST.size() - 1) * 0.5) * 0.9, 0, 0)))
		cam.position = Vector3(0, 1.1, 6.2)
		cam.look_at(Vector3(0, 0.9, 0))
	else:
		npcs.append(_npc(_person, Vector3.ZERO))
	var frames := int(_seconds * 60.0)
	for i in frames:
		if _view != "cast":
			# (clips with root motion walk off: the camera follows the hips over the ground)
			var sk := npcs[0].find_child("Skeleton3D", true, false) as Skeleton3D
			var at := npcs[0].global_position
			if sk and sk.find_bone("Hips") >= 0:
				at = sk.global_transform * sk.get_bone_global_pose(sk.find_bone("Hips")).origin
				at.y = 0.0
			if _view == "side":
				cam.position = at + Vector3(3.2, 1.0, 0)
				cam.look_at(at + Vector3(0, 0.9, 0))
			elif _view == "face" or _view == "hair":
				# (at the person's head: its height its own; milestone 261's "hair" from behind and above, three-quarters)
				var head := at + Vector3(0, 1.5, 0)
				var ps := sk.find_child("Skeleton3D", true, false) as Skeleton3D if sk else null
				if ps and ps.find_bone("Head") >= 0:
					head = ps.global_transform * ps.get_bone_global_pose(ps.find_bone("Head")).origin + Vector3(0, 0.07, 0)
				if _view == "hair":
					cam.position = head + Vector3(0.45, 0.3, -0.45) * (_face_dist / 0.62)
				else:
					cam.position = head + Vector3(0.12, 0.02, 0.62) * (_face_dist / 0.62)
				cam.look_at(head)
				if _target:
					# (the target circling 0.8 m before the face: 25 degrees to each side, 15 up and down)
					var a := TAU * float(i) / float(maxi(frames, 1))
					_target.global_position = head + Vector3(sin(a) * 0.37, cos(a) * 0.21, 0.8)
			else:
				cam.position = at + Vector3(0.4, 1.1, 3.4)
				cam.look_at(at + Vector3(0, 0.9, 0))
		await process_frame
		if i % _every == _every - 1:
			await RenderingServer.frame_post_draw
			root.get_texture().get_image().save_png("%s/f%04d.png" % [_out, i / _every])
	# (milestone 247: what the people cost the renderer — the last frame's draw calls and primitives, all passes, and the
	# shadow passes' own from FellowEngine's statistics)
	var draws := RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME)
	var prims := RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME)
	print("person_look: %d frames; the last: %d draw calls, %d primitives" % [frames, draws, prims])
	quit()

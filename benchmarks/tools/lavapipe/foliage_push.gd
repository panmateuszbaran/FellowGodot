extends SceneTree
## Decision 0515's check: plants pushed aside by FellowFoliagePusher3D. A meadow — a MultiMesh of grass clumps whose
## material bends in FellowEngine's wind (`fellow_wind`), and/or a flat FellowTerrain3D whose grass near the camera is
## drawn as blades (FellowStrands) — and balls rolling through it, each with a pusher at its centre. Saves a PNG at each
## of the shot times from each view and prints one JSON line (FOLIAGE_PUSH {...}): the shots, how many times the
## pushers were handed to the renderer in all and after the balls stopped, and the frames' CPU times.
##
##   godot --path <project> --resolution 480x270 --fixed-fps 30 -s foliage_push.gd -- --out=<dir>
##       [--grass=meshes|strands|both|none] [--balls=1] [--motion=roll|still|circle] [--pushers=1] [--radius=0.45] [--trail=0.5]
##       [--strength=1] [--trample=<0..1> [--trample_time=20]] [--wind=<m/s>] [--sheen=0.6] [--shots=0.4,1.2,2.0,3.0] [--views=side,top] [--clumps=60] [--frames=<n>]
##
## --pushers=0 (the balls without pushers) is the meadow as it was before decision 0515.

var _args := {}
var _frame := 0
var _shots: PackedFloat32Array
var _shot_i := 0
var _views: PackedStringArray
var _cam: Camera3D
var _balls: Array[Node3D] = []
var _result := {"shots": [], "frame_ms": []}
var _sends_at_stop := -1
var _last_usec := 0
const FPS := 30.0
const STOP_AT := 2.4 # s: the balls roll until then


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--"):
			var kv := a.substr(2).split("=", true, 1)
			_args[kv[0]] = kv[1] if kv.size() > 1 else "true"
	DirAccess.make_dir_recursive_absolute(_args.get("out", "user://foliage_push"))
	_shots = PackedFloat32Array(Array(_args.get("shots", "0.4,1.2,2.0,3.0").split(",")).map(func(s): return float(s)))
	_views = _args.get("views", "side,top").split(",")
	var w := Node3D.new()
	root.add_child(w)
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.55, 0.68, 0.82)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.45, 0.5, 0.55)
	env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	var we := WorldEnvironment.new()
	we.environment = env
	w.add_child(we)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, 30, 0)
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 30.0
	w.add_child(sun)

	var grass: String = _args.get("grass", "meshes")
	var ground := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(40, 40)
	var gm := StandardMaterial3D.new()
	gm.albedo_color = Color(0.32, 0.25, 0.16)
	gm.roughness = 1.0
	plane.material = gm
	ground.mesh = plane
	if grass != "strands":
		w.add_child(ground)
	if grass == "meshes" or grass == "both":
		w.add_child(_meadow(int(_args.get("clumps", "60"))))
	if grass == "strands" or grass == "both":
		w.add_child(_terrain())
	if _args.has("wind") and ClassDB.class_exists("FellowWind3D"):
		var wind = ClassDB.instantiate("FellowWind3D")
		wind.speed = float(_args["wind"])
		wind.gustiness = 0.0
		w.add_child(wind)

	# The balls: rolling across the meadow (at z = 0, 0.9, -0.9, ...), a pusher at each one's centre.
	var balls := int(_args.get("balls", "1"))
	var motion: String = _args.get("motion", "roll")
	for i in balls:
		var b := MeshInstance3D.new()
		var s := SphereMesh.new()
		s.radius = 0.35
		s.height = 0.7
		var bm := StandardMaterial3D.new()
		bm.albedo_color = Color(0.75, 0.72, 0.68)
		s.material = bm
		b.mesh = s
		w.add_child(b)
		if _args.get("pushers", "1") == "1" and ClassDB.class_exists("FellowFoliagePusher3D"):
			var p = ClassDB.instantiate("FellowFoliagePusher3D")
			p.radius = float(_args.get("radius", "0.45"))
			p.trail = float(_args.get("trail", "0.5"))
			p.strength = float(_args.get("strength", "1"))
			p.trample = float(_args.get("trample", "0")) # decision 0520
			p.trample_time = float(_args.get("trample_time", "20"))
			b.add_child(p)
		_balls.append(b)
	_place_balls(0.0)

	_cam = Camera3D.new()
	_cam.fov = 50.0
	w.add_child(_cam)
	_cam.make_current()
	_last_usec = Time.get_ticks_usec()


# A clump of blades: thin, curved, leaning out, about the origin (0.45 m tall), its normals up and out.
func _clump() -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var rng := RandomNumberGenerator.new()
	rng.seed = 11
	for i in 9:
		var a := rng.randf() * TAU
		var at := Vector3(cos(a), 0, sin(a)) * rng.randf_range(0.0, 0.06)
		var out := Vector3(cos(a + 0.4), 0, sin(a + 0.4))
		var side := Vector3(-out.z, 0, out.x) * 0.012
		var h := rng.randf_range(0.32, 0.45)
		var lean := rng.randf_range(0.05, 0.15)
		var prev_l := at - side
		var prev_r := at + side
		for k in range(1, 5):
			var t := k / 4.0
			var c := at + Vector3(0, h * t, 0) + out * (lean * t * t)
			var wd := 1.0 - t * 0.85
			var l := c - side * wd
			var r := c + side * wd
			var n := (Vector3.UP + out * 0.4).normalized()
			for v in [prev_l, prev_r, r, prev_l, r, l]:
				st.set_normal(n)
				st.set_color(Color(t, t, t))
				st.add_vertex(v)
			prev_l = l
			prev_r = r
	return st.commit()


func _meadow(per_side: int) -> MultiMeshInstance3D:
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.32, 0.55, 0.2)
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.roughness = 0.9
	mat.vertex_color_use_as_albedo = false
	mat.set("wind", true)
	mat.set("wind_height", 0.45)
	mat.set("wind_bend", 1.0)
	mat.set("wind_sheen", float(_args.get("sheen", "0.6"))) # (--sheen: milestone 366)
	var mesh := _clump()
	mesh.surface_set_material(0, mat)
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.mesh = mesh
	mm.instance_count = per_side * per_side
	var rng := RandomNumberGenerator.new()
	rng.seed = 5
	var step := 9.0 / per_side
	for z in per_side:
		for x in per_side:
			var p := Vector3((x + rng.randf()) * step - 4.5, 0.0, (z + rng.randf()) * step - 4.5)
			var b := Basis(Vector3.UP, rng.randf() * TAU).scaled(Vector3.ONE * rng.randf_range(0.8, 1.2))
			mm.set_instance_transform(z * per_side + x, Transform3D(b, p))
	var mmi := MultiMeshInstance3D.new()
	mmi.multimesh = mm
	return mmi


# A flat terrain 64 m a side (its origin at its corner: placed so it is centred), grass on its one layer drawn as blades
# within 15 m.
func _terrain() -> Node3D:
	var n := 65
	var heights := PackedFloat32Array()
	heights.resize(n * n)
	var img := Image.create_from_data(n, n, false, Image.FORMAT_RF, heights.to_byte_array())
	var t = ClassDB.instantiate("FellowTerrain3D")
	t.vertex_spacing = 1.0
	var l = ClassDB.instantiate("FellowTerrainLayer")
	l.albedo_color = Color(0.3, 0.26, 0.16)
	l.roughness = 0.95
	t.layers = [l]
	t.heightmap = img
	var g = ClassDB.instantiate("FellowTerrainFoliage")
	var box := BoxMesh.new()
	box.size = Vector3(0.1, 0.3, 0.1)
	g.mesh = box
	g.layer = 0
	g.density = float(_args.get("tufts", "20"))
	g.range = 30.0
	g.strand_range = 15.0
	g.strand_blades = 24
	g.strand_spread = 0.15
	g.cast_shadows = false # (the boxes the blades stand for)
	t.foliage = [g]
	t.position = Vector3(-32, 0, -32)
	return t


func _place_balls(t: float) -> void:
	var motion: String = _args.get("motion", "roll")
	if motion == "circle":
		# (a soak: the balls going round circles of 2-3.5 m through the meadow, for as long as it runs)
		for i in _balls.size():
			var r := 2.0 + 0.2 * i
			var a := t * 1.5 / r + i * 0.8
			_balls[i].position = Vector3(cos(a) * r, 0.35, sin(a) * r)
		return
	var tt := minf(t, STOP_AT)
	for i in _balls.size():
		var z := 0.0 if i == 0 else (0.9 * ((i + 1) / 2) * (1 if i % 2 == 1 else -1))
		var x := -3.0 + 1.5 * tt if motion == "roll" else 0.0
		_balls[i].position = Vector3(x, 0.35, z)
		_balls[i].rotation = Vector3(0, 0, -x / 0.35)


func _view(name: String) -> void:
	if name == "top":
		_cam.position = Vector3(0.0, 6.0, 0.01)
		_cam.look_at(Vector3(0, 0, 0))
	else:
		_cam.position = Vector3(0.6, 1.5, 3.2)
		_cam.look_at(Vector3(0.0, 0.15, 0.0))


func _process(_delta: float) -> bool:
	# (--motion=circle: a soak's samples every 10 s of the game's time: memory, objects, resources, RIDs drawn)
	if _args.get("motion", "") == "circle" and _frame % int(FPS * 10.0) == 0:
		if not _result.has("samples"):
			_result["samples"] = []
		_result.samples.append([_frame / FPS, OS.get_static_memory_usage(), Performance.get_monitor(Performance.OBJECT_COUNT),
				Performance.get_monitor(Performance.OBJECT_RESOURCE_COUNT), Performance.get_monitor(Performance.RENDER_VIDEO_MEM_USED)])
	var now := Time.get_ticks_usec()
	_result.frame_ms.append((now - _last_usec) / 1000.0)
	_last_usec = now
	var t := _frame / FPS
	_place_balls(t)
	if _sends_at_stop < 0 and t >= STOP_AT and ClassDB.class_exists("FellowFoliagePusher3D"):
		_sends_at_stop = ClassDB.class_call_static("FellowFoliagePusher3D", "get_send_count")
	# Each shot: the views one after another (the camera moved, two frames drawn, then saved: three frames a view; the
	# viewport's texture is a frame behind).
	if _shot_i < _shots.size() and _frame >= int(round(_shots[_shot_i] * FPS)):
		var k := _frame - int(round(_shots[_shot_i] * FPS))
		var vi := k / 3
		if vi < _views.size():
			if k % 3 == 0:
				_view(_views[vi])
			elif k % 3 == 2:
				var path := "%s/%s_%.1f.png" % [_args.get("out", "user://foliage_push"), _views[vi], _shots[_shot_i]]
				root.get_texture().get_image().save_png(path)
				_result.shots.append(path.get_file())
		else:
			_shot_i += 1
	_frame += 1
	var end := int(_args.get("frames", str(int((_shots[_shots.size() - 1] + 0.5) * FPS) + _views.size() * 3 + 2)))
	if _frame >= end:
		if ClassDB.class_exists("FellowFoliagePusher3D"):
			_result["sends"] = ClassDB.class_call_static("FellowFoliagePusher3D", "get_send_count")
			_result["sends_after_stop"] = int(_result.sends) - maxi(_sends_at_stop, 0)
			_result["trample_stamps"] = ClassDB.class_call_static("FellowFoliagePusher3D", "get_trample_stamp_count")
		var ms: Array = _result.frame_ms.slice(10)
		ms.sort()
		_result["frame_ms_median"] = ms[ms.size() / 2] if not ms.is_empty() else 0.0
		_result.erase("frame_ms")
		print("FOLIAGE_PUSH ", JSON.stringify(_result))
		return true
	return false

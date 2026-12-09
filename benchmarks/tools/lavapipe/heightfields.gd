extends SceneTree
## Decision 0511's check: a frame with many secondary passes — particle colliders' heightfields updated every frame
## (GPUParticlesCollisionHeightField3D, UPDATE_MODE_ALWAYS), shadowed omni lights' cubes and SDFGI's regions — and
## particles colliding with the heightfields. Run with FELLOW_LOG_ALLOCATIONS=1 to see Godot's ring of instance buffers
## grow ("ring buffer: RENDER_LIST_SECONDARY"); prints FellowEngine's counts of passes that went on in the frame's list
## and saves the last frame.
##
##   godot --path <project> --resolution 320x180 --fixed-fps 30 -s heightfields.gd -- [--heightfields=16] [--lights=4]
##       [--frames=12] [--sdfgi=true] [--out=<png>] [--set=<project setting>=<value>]...

var _args := {}
var _frame := 0


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--set="):
			var kv := a.substr(6).split("=", true, 1)
			var v: Variant = str_to_var(kv[1])
			ProjectSettings.set_setting(kv[0], v if v != null else kv[1])
		elif a.begins_with("--"):
			var kv := a.substr(2).split("=", true, 1)
			_args[kv[0]] = kv[1] if kv.size() > 1 else "true"
	var w := Node3D.new()
	root.add_child(w)
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.25, 0.3, 0.38)
	env.sdfgi_enabled = _args.get("sdfgi", "true") == "true"
	var we := WorldEnvironment.new()
	we.environment = env
	w.add_child(we)
	var sun := DirectionalLight3D.new()
	sun.rotation = Vector3(-0.8, 0.5, 0.0)
	sun.shadow_enabled = true
	w.add_child(sun)
	var cam := Camera3D.new()
	cam.position = Vector3(0, 9, 16)
	cam.rotation.x = -0.55
	w.add_child(cam)
	cam.current = true
	var ground := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(40, 40)
	ground.mesh = plane
	w.add_child(ground)
	var gray := StandardMaterial3D.new()
	gray.albedo_color = Color(0.7, 0.68, 0.62)
	# Blocks for the heightfields to see, the lights to shadow and SDFGI to voxelize.
	for i in 24:
		var mi := MeshInstance3D.new()
		var box := BoxMesh.new()
		box.size = Vector3(1.0, 0.6 + (i % 4) * 0.5, 1.0)
		mi.mesh = box
		mi.material_override = gray
		mi.position = Vector3((i % 6) * 3.0 - 7.5, box.size.y * 0.5, float(i / 6) * 3.0 - 4.5)
		w.add_child(mi)
	for i in int(_args.get("lights", "4")):
		var l := OmniLight3D.new()
		l.position = Vector3(i * 4.0 - 6.0, 2.5, 1.0)
		l.omni_range = 6.0
		l.light_energy = 2.0
		l.shadow_enabled = true
		w.add_child(l)
	# Heightfields over the blocks, each re-rendered every frame, each with a few particles falling on it.
	var pm := ParticleProcessMaterial.new()
	pm.collision_mode = ParticleProcessMaterial.COLLISION_RIGID
	pm.gravity = Vector3(0, -9.8, 0)
	pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_BOX
	pm.emission_box_extents = Vector3(1.5, 0.1, 1.5)
	var dot := SphereMesh.new()
	dot.radius = 0.06
	dot.height = 0.12
	var n := int(_args.get("heightfields", "16"))
	for i in n:
		var hf := GPUParticlesCollisionHeightField3D.new()
		hf.size = Vector3(4.0, 6.0, 4.0)
		hf.resolution = GPUParticlesCollisionHeightField3D.RESOLUTION_256
		hf.update_mode = GPUParticlesCollisionHeightField3D.UPDATE_MODE_ALWAYS
		hf.position = Vector3((i % 4) * 4.0 - 6.0, 2.5, float(i / 4) * 4.0 - 6.0)
		w.add_child(hf)
		var p := GPUParticles3D.new()
		p.amount = 32
		p.process_material = pm
		p.draw_pass_1 = dot
		p.position = hf.position + Vector3(0, 3.0, 0)
		p.fixed_fps = 30
		p.interpolate = false
		p.use_fixed_seed = true
		p.seed = i + 1
		p.preprocess = 0.5
		w.add_child(p)


func _process(_delta: float) -> bool:
	_frame += 1
	if _frame >= int(_args.get("frames", "12")):
		var st: Dictionary = RenderingServer.fellow_get_stats() if RenderingServer.has_method("fellow_get_stats") else {}
		print("HEIGHTFIELDS ", JSON.stringify({"frames": _frame, "passes_appended": st.get("cpu_passes_appended", -1),
				"shadow_cycles_appended": st.get("cpu_shadow_cycles_appended", -1)}))
		if _args.has("out"):
			root.get_texture().get_image().save_png(_args["out"])
		return true
	return false

extends SceneTree
## Decision 0511's measurement: a scene's materials, their shaders not in Godot's shader cache (each run's code is new),
## set up and drawn first without SDFGI; then the environment's SDFGI turned on, which enables Forward+'s advanced
## shader group (the SDF and GI passes' variants) for shaders that are valid already. Prints the time of each frame from
## the switch on, and FellowEngine's shader statistics over them.
##
##   godot --path <project> --resolution 320x180 -s late_group.gd -- [--materials=12] [--frames=6]
##       [--set=<project setting>=<value>]...

var _args := {}
var _sets: Array[String] = []
var _env: Environment
var _frame := 0
var _switch := 4
var _last := 0
var _t0 := 0
var _times: Array = []
var _stats0 := {}

const KEYS := ["cost_shader_variants", "cost_shader_variant_usec", "cost_shader_waits", "cost_shader_wait_usec",
		"cost_shader_lazy_creates", "cost_glsl_compiles", "cost_glsl_compile_usec", "cost_pipelines_async",
		"cost_pipelines_sync", "cost_pipeline_waits", "cost_pipeline_wait_usec"]


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--set="):
			_sets.append(a.substr(6))
		elif a.begins_with("--"):
			var kv := a.substr(2).split("=", true, 1)
			_args[kv[0]] = kv[1] if kv.size() > 1 else "true"
	for s in _sets:
		var kv := s.split("=", true, 1)
		var v: Variant = str_to_var(kv[1])
		ProjectSettings.set_setting(kv[0], v if v != null else kv[1])
	var root3d := Node3D.new()
	root.add_child(root3d)
	_env = Environment.new()
	_env.background_mode = Environment.BG_COLOR
	_env.background_color = Color(0.3, 0.35, 0.4)
	_env.sdfgi_enabled = false
	var we := WorldEnvironment.new()
	we.environment = _env
	root3d.add_child(we)
	var sun := DirectionalLight3D.new()
	sun.rotation = Vector3(-0.9, 0.6, 0.0)
	root3d.add_child(sun)
	var cam := Camera3D.new()
	cam.position = Vector3(0, 3.5, 9)
	cam.rotation.x = -0.35
	root3d.add_child(cam)
	cam.current = true
	var floor_mesh := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(30, 30)
	floor_mesh.mesh = plane
	root3d.add_child(floor_mesh)
	# Code no earlier run had: a constant from this run's clock in each material's shader.
	var nonce := Time.get_ticks_usec() % 1000003 + int(Time.get_unix_time_from_system()) % 100000
	var n := int(_args.get("materials", "12"))
	for i in n:
		var sh := Shader.new()
		sh.code = "shader_type spatial;\nuniform vec4 tint = vec4(%.4f, %.4f, %.4f, 1.0);\nvoid fragment() {\n\tfloat k = 0.5 + 0.5 * sin(VERTEX.x * %d.0 + %d.0);\n\tALBEDO = tint.rgb * k;\n\tROUGHNESS = 0.%d;\n}\n" % [
				fmod(i * 0.37, 1.0), fmod(i * 0.61, 1.0), fmod(i * 0.83, 1.0), i + 1, nonce + i, 3 + i % 6]
		var mat := ShaderMaterial.new()
		mat.shader = sh
		var mi := MeshInstance3D.new()
		var box := BoxMesh.new()
		box.size = Vector3(0.8, 0.8 + 0.1 * (i % 5), 0.8)
		mi.mesh = box
		mi.material_override = mat
		mi.position = Vector3((i % 6) * 1.3 - 3.25, 0.5, -float(i / 6) * 1.6)
		root3d.add_child(mi)
	_last = Time.get_ticks_usec()


func _process(_delta: float) -> bool:
	_frame += 1
	var now := Time.get_ticks_usec()
	if _frame == _switch:
		# The frames before drew the materials without SDFGI: their shaders valid with the base group alone.
		_stats0 = RenderingServer.fellow_get_stats() if RenderingServer.has_method("fellow_get_stats") else {}
		_env.sdfgi_enabled = true
		_t0 = now
	elif _frame > _switch:
		_times.append(snappedf((now - _last) / 1000.0, 0.1))
	_last = now
	if _frame > _switch + int(_args.get("frames", "6")):
		var st: Dictionary = RenderingServer.fellow_get_stats() if RenderingServer.has_method("fellow_get_stats") else {}
		var d := {}
		for k in KEYS:
			if st.has(k):
				d[k] = st[k] - _stats0.get(k, 0)
		print("LATE_GROUP ", JSON.stringify({"frames_ms": _times, "total_s": snappedf((now - _t0) / 1e6, 0.001),
				"max_threads": ProjectSettings.get_setting("threading/worker_pool/max_threads", -1), "cpus": OS.get_processor_count(), "sets": _sets, "stats": d}))
		return true
	return false

extends SceneTree
## FellowEngine milestones 278-282 (decisions 0418-0422): the strand rasterizer's cost against what it replaces, in one
## process, alternating (A B A B ...): FellowHair3D's ribbons against its strands, and FellowTerrainFoliage's meshes
## against its grass blades.
##
##   godot --path benchmarks/project --resolution 1920x1080 -s res://bench/strands_bench.gd -- --out=<dir>
##       [--what=hair,grass] [--rounds=2] [--settle=90] [--frames=240] [--heads=4] [--strands=10000]
##       [--grass_range=20] [--grass_density=3] [--grass_blades=32] [--clump=<0-1>] [--frizz=<m>] (milestone 330)
##       [--hair_modes=ribbons,strands,fibres] (milestone 460: "fibres", the strands lit as fibres, decision 0614's
##       FellowHair3D.shading SHADING_FIBRES; the default "ribbons,strands")
##
## Hair: --heads heads in a row (a sphere on a neck, hair 0.32 m of --strands strands), seen close (1.2 m from the middle)
## and as a group (4 m). Grass: a flat 256 m FellowTerrain3D with a grass kind (a crossed-quad mesh, --grass_density a
## m², 60 m), seen from 1.6 m over it. Each configuration: --settle frames, then --frames measured — the root viewport's
## GPU time and the wall clock's frame (medians), and with --passes=1 the GPU passes between the renderer's timestamps
## (means; `rendering/fellow/profiling/pass_timestamps`, which fences them: run it apart from the totals). One JSON line:
## STRANDS_BENCH {...}; on lavapipe the times are relative only (it rasterizes on the CPU).

var args := {}
var out_dir := ""
var root3d: Node3D
var cam: Camera3D
var hairs := []
var terrain: Node3D
var grass_kind: Resource
var configs := []
var results := {}


func _arg(name: String, default: String) -> String:
	return args.get(name, default)


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--") and a.contains("="):
			var kv := a.substr(2).split("=", true, 1)
			args[kv[0]] = kv[1]
	out_dir = _arg("out", "user://strands_bench")
	# --tiled=0 (milestone 288): the strand rasterizer without its tiles (rendering/fellow/strands/tiled).
	if _arg("tiled", "1") == "0":
		ProjectSettings.set_setting("rendering/fellow/strands/tiled", false)
	# --tile_chunk=<n> (milestone 289): a dense tile's entries a workgroup takes (rendering/fellow/strands/tile_chunk).
	if _arg("tile_chunk", "") != "":
		ProjectSettings.set_setting("rendering/fellow/strands/tile_chunk", int(_arg("tile_chunk", "1024")))
	# --passes=1: the renderer's per-pass timestamps (they fence the passes: the GPU's total is then not comparable).
	if _arg("passes", "0") == "1":
		ProjectSettings.set_setting("rendering/fellow/profiling/pass_timestamps", true)
	DirAccess.make_dir_recursive_absolute(out_dir)
	root3d = Node3D.new()
	get_root().add_child(root3d)
	get_root().use_taa = true
	var env := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_SKY
	e.sky = Sky.new()
	e.sky.sky_material = ProceduralSkyMaterial.new()
	e.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	env.environment = e
	root3d.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-40, 140, 0)
	sun.shadow_enabled = true
	root3d.add_child(sun)
	cam = Camera3D.new()
	cam.fov = 60.0
	root3d.add_child(cam)
	cam.current = true
	RenderingServer.viewport_set_measure_render_time(get_root().get_viewport_rid(), true)
	var what := _arg("what", "hair,grass").split(",")
	var rounds := int(_arg("rounds", "2"))
	for r in rounds:
		if what.has("hair"):
			for mode in _arg("hair_modes", "ribbons,strands").split(","):
				for view in ["close", "group"]:
					configs.append({"what": "hair", "mode": mode, "view": view})
		if what.has("grass"):
			for mode in ["meshes", "strands"]:
				configs.append({"what": "grass", "mode": mode, "view": "meadow"})
	_run.call_deferred()


func _material(c: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.roughness = 0.7
	return m


func _make_hair() -> void:
	var heads := int(_arg("heads", "4"))
	for i in heads:
		var head := Node3D.new()
		head.position = Vector3((float(i) - (heads - 1) * 0.5) * 0.6, 1.6, 0.0)
		root3d.add_child(head)
		var skull := MeshInstance3D.new()
		var sm := SphereMesh.new()
		sm.radius = 0.1
		sm.height = 0.23
		skull.mesh = sm
		skull.set_surface_override_material(0, _material(Color(0.78, 0.6, 0.5)))
		head.add_child(skull)
		var hair := FellowHair3D.new()
		hair.scalp_center = Vector3(0, 0.012, 0)
		hair.strand_count = int(_arg("strands", "10000"))
		hair.seed = i
		hair.clump = float(_arg("clump", "0")) # (milestone 330, decision 0482)
		hair.frizz = float(_arg("frizz", "0"))
		head.add_child(hair)
		hairs.append(hair)


func _make_grass() -> void:
	if not ClassDB.class_exists("FellowTerrain3D"):
		return
	var n := 257
	var h := PackedFloat32Array()
	h.resize(n * n)
	terrain = ClassDB.instantiate("FellowTerrain3D")
	var layer = ClassDB.instantiate("FellowTerrainLayer")
	layer.albedo_color = Color(0.3, 0.42, 0.2)
	terrain.layers = [layer]
	terrain.heightmap = Image.create_from_data(n, n, false, Image.FORMAT_RF, h.to_byte_array())
	terrain.splat_map = Image.create(n, n, false, Image.FORMAT_RGBA8) # (the base layer everywhere)
	terrain.position = Vector3(-128, 0, -128)
	# A crossed pair of quads (a grass clump's card), double-sided.
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for a in [0.0, PI * 0.5]:
		var d := Vector3(cos(a), 0, sin(a)) * 0.15
		var q := [-d, d, d + Vector3(0, 0.35, 0), -d + Vector3(0, 0.35, 0)]
		for idx in [0, 1, 2, 0, 2, 3]:
			st.set_uv(Vector2(1.0 if q[idx].dot(d) > 0.0 else 0.0, 1.0 - q[idx].y / 0.35))
			st.add_vertex(q[idx])
	st.generate_normals()
	var card := st.commit()
	var cm := _material(Color(0.25, 0.45, 0.15))
	cm.cull_mode = BaseMaterial3D.CULL_DISABLED
	card.surface_set_material(0, cm)
	grass_kind = ClassDB.instantiate("FellowTerrainFoliage")
	grass_kind.mesh = card
	grass_kind.density = float(_arg("grass_density", "3"))
	grass_kind.range = 60.0
	grass_kind.strand_blades = int(_arg("grass_blades", "32"))
	terrain.foliage = [grass_kind]
	root3d.add_child(terrain)


func _set_config(c: Dictionary) -> void:
	for hair in hairs:
		hair.visible = c.what == "hair"
		hair.render_mode = FellowHair3D.RENDER_MODE_STRANDS if c.mode in ["strands", "fibres"] else FellowHair3D.RENDER_MODE_RIBBONS
		if c.what == "hair" and "shading" in hair:
			hair.set("shading", 1 if c.mode == "fibres" else 0) # (milestone 460: SHADING_FIBRES, else SHADING_KAJIYA_KAY)
	if terrain:
		terrain.visible = c.what == "grass"
		var r := float(_arg("grass_range", "20")) if c.mode == "strands" else 0.0
		if grass_kind.strand_range != r:
			grass_kind.strand_range = r # (the kind scattered again)
	if c.what == "hair":
		var d := 1.2 if c.view == "close" else 4.0
		cam.look_at_from_position(Vector3(0.0, 1.62, -d), Vector3(0, 1.5, 0))
	else:
		cam.look_at_from_position(Vector3(0.0, 1.6, -30.0), Vector3(0.0, 0.0, 0.0))


func _median(a: Array) -> float:
	if a.is_empty():
		return 0.0
	var s := a.duplicate()
	s.sort()
	return s[s.size() / 2]


func _run() -> void:
	if _arg("what", "hair,grass").contains("hair"):
		_make_hair()
	if _arg("what", "hair,grass").contains("grass"):
		_make_grass()
	var settle := int(_arg("settle", "90"))
	var frames := int(_arg("frames", "240"))
	var rd := RenderingServer.get_rendering_device()
	for c in configs:
		_set_config(c)
		for i in settle:
			await process_frame
		var gpu := []
		var wall := []
		var passes := {}
		var pass_frames := 0
		var last := Time.get_ticks_usec()
		for i in frames:
			await process_frame
			var now := Time.get_ticks_usec()
			wall.append((now - last) / 1000.0)
			last = now
			gpu.append(RenderingServer.viewport_get_measured_render_time_gpu(get_root().get_viewport_rid()))
			var n := rd.get_captured_timestamps_count() if rd else 0
			if n > 1:
				pass_frames += 1
				for k in range(1, n):
					var name := rd.get_captured_timestamp_name(k - 1)
					var dt := float(rd.get_captured_timestamp_gpu_time(k) - rd.get_captured_timestamp_gpu_time(k - 1)) / 1e6
					passes[name] = float(passes.get(name, 0.0)) + dt
		var key := "%s_%s_%s" % [c.what, c.mode, c.view]
		var row := {"gpu_ms": snappedf(_median(gpu), 0.001), "frame_ms": snappedf(_median(wall), 0.001)}
		var named := {}
		for name in passes:
			if pass_frames > 0 and (name.contains("Strands") or name.contains("Opaque") or name.contains("Shadow") or name.contains("Depth")):
				named[name] = snappedf(passes[name] / pass_frames, 0.001)
		row["passes"] = named
		if not results.has(key):
			results[key] = []
		results[key].append(row)
		get_root().get_texture().get_image().save_png(out_dir.path_join("%s.png" % key))
		print("strands_bench: %s gpu %.3f ms frame %.3f ms" % [key, row.gpu_ms, row.frame_ms])
	print("STRANDS_BENCH " + JSON.stringify(results))
	var f := FileAccess.open(out_dir.path_join("strands_bench.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify(results, "  "))
	f.close()
	quit(0)

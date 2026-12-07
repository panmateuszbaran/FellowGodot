extends SceneTree
## Decision 0495's measurement: a game's frames with RenderingServer.render_loop_enabled = false, against the same frames
## with its root viewport inactive, wall time per frame. Stock draws every viewport in a frame after an RD resource was
## freed — only not presenting it — and a UI with rounded StyleBoxFlats redrawn every frame (a ProgressBar whose value
## changes) frees its polygons' buffers every frame. --change_material: a material changed every frame (frees nothing).
##   godot --path <project> --fixed-fps 60 --resolution 1280x720 -s <this file> -- [--scene=res://main.tscn] [--frames=60]
##         [--change_material] [--call=<a method of the scene's root, e.g. _start>] [--expr=<an Expression on the root>]
##         [--skip=false] (rendering/fellow/frame/skip_unpresented_viewports set at run time)

var args := {}


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		var kv := a.trim_prefix("--").split("=", true, 1)
		args[kv[0]] = kv[1] if kv.size() > 1 else "true"
	if args.has("skip"):
		ProjectSettings.set_setting("rendering/fellow/frame/skip_unpresented_viewports", args["skip"] == "true")
	var scene: Node = load(args.get("scene", str(ProjectSettings.get_setting("application/run/main_scene")))).instantiate()
	root.add_child(scene)
	_run.call_deferred(scene)


func _frames(n: int, mat: StandardMaterial3D) -> float:
	var t0 := Time.get_ticks_usec()
	for i in n:
		if mat != null:
			mat.albedo_color = Color(randf(), randf(), randf())
		await process_frame
	return (Time.get_ticks_usec() - t0) / 1000.0 / n


func _run(scene: Node) -> void:
	var n := int(args.get("frames", "60"))
	var mat: StandardMaterial3D = null
	if args.has("change_material"):
		# A material of its own changed every frame (as Świetliki's lantern): an RD resource freed every frame.
		var mi := MeshInstance3D.new()
		mi.mesh = BoxMesh.new()
		mat = StandardMaterial3D.new()
		mi.material_override = mat
		scene.add_child(mi)
	if args.has("call"):
		scene.call(args["call"])
	if args.has("expr"):
		var e := Expression.new()
		if e.parse(args["expr"]) == OK:
			e.execute([], scene)
	for i in 30: # pipelines compiled, the scene drawn once
		await process_frame
	var drawn := await _frames(n, mat)
	RenderingServer.render_loop_enabled = false
	var loop_off := await _frames(n, mat)
	RenderingServer.render_loop_enabled = true
	RenderingServer.viewport_set_active(root.get_viewport_rid(), false)
	var inactive := await _frames(n, mat)
	RenderingServer.viewport_set_active(root.get_viewport_rid(), true)
	print("RENDER_LOOP_OFF ", JSON.stringify({"frames": n, "drawn_ms": snappedf(drawn, 0.1), "render_loop_off_ms": snappedf(loop_off, 0.1),
		"viewport_inactive_ms": snappedf(inactive, 0.1), "change_material": mat != null,
		"skip_unpresented_viewports": ProjectSettings.get_setting("rendering/fellow/frame/skip_unpresented_viewports", null)}))
	quit()

extends SceneTree
## Decision 0496's measurement: a scene's first frames on a renderer that compiles its pipelines as they are asked for
## (lavapipe compiles every one with LLVM, every run: each start is a first start). From loading the scene, the time
## to each of the first frames drawn and how long each took, with FellowEngine's pipeline statistics.
##   godot --path <project> --resolution 1280x720 -s <this file> -- [--scene=res://x.tscn] [--frames=30] [--hold=false]
##         [--call=<a method of the scene's root>] [--seconds=<stop after>]
## --hold sets rendering/fellow/frame/hold_speculative_pipelines before the scene loads.

var args := {}
var t0 := 0
var frames: Array = []
var last := 0
var stats0 := {}


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		var kv := a.trim_prefix("--").split("=", true, 1)
		args[kv[0]] = kv[1] if kv.size() > 1 else "true"
	if args.has("hold"):
		ProjectSettings.set_setting("rendering/fellow/frame/hold_speculative_pipelines", args["hold"] == "true")
	stats0 = RenderingServer.fellow_get_stats()
	t0 = Time.get_ticks_usec()
	last = t0
	var res = load(args.get("scene", str(ProjectSettings.get_setting("application/run/main_scene"))))
	var scene: Node = res.instantiate() if res is PackedScene else res.new() # a scene, or a node script that builds one (FellowBench's labs)
	root.add_child(scene)
	if args.has("call"):
		scene.call(args["call"])
	RenderingServer.frame_post_draw.connect(_drawn)


func _drawn() -> void:
	var now := Time.get_ticks_usec()
	frames.append([snappedf((now - t0) / 1e6, 0.001), snappedf((now - last) / 1000.0, 0.1)])
	last = now
	if frames.size() >= int(args.get("frames", "30")) or (now - t0) / 1e6 > float(args.get("seconds", "600")):
		var s := RenderingServer.fellow_get_stats()
		var d := {}
		for k in ["cost_pipelines_async", "cost_pipeline_async_usec", "cost_pipelines_sync", "cost_pipeline_waits",
				"cost_pipeline_wait_usec", "cost_shader_variants", "pipeline_ubershader_draws", "pipeline_fallback_draws"]:
			if s.has(k):
				d[k] = s[k] - stats0.get(k, 0)
		print("FIRST_FRAMES ", JSON.stringify({"first_frame_s": frames[0][0], "frames": frames,
			"hold": ProjectSettings.get_setting("rendering/fellow/frame/hold_speculative_pipelines", null), "stats": d,
			"cpus": OS.get_processor_count()}))
		RenderingServer.frame_post_draw.disconnect(_drawn)
		quit()

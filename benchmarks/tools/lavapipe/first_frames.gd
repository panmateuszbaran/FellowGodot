extends SceneTree
## Decision 0496's measurement: a scene's first frames on a renderer that compiles its pipelines as they are asked for
## (lavapipe compiles every one with LLVM, every run: each start is a first start). From loading the scene, the time
## to each of the first frames drawn and how long each took, with FellowEngine's pipeline statistics.
##   godot --path <project> --resolution 1280x720 -s <this file> -- [--scene=res://x.tscn] [--frames=30] [--hold=false]
##         [--call=<a method of the scene's root>] [--seconds=<stop after>] [--skip=true] [--until_complete=true]
##         [--set=<project setting>=<value>]...
## --hold sets rendering/fellow/frame/hold_speculative_pipelines before the scene loads (decision 0496, rejected).
## Decision 0500: --skip sets rendering/fellow/frame/skip_uncompiled_draws (draws whose ubershader is not compiled left
## out, not waited for); each frame then also has the draws left out, the compilations in flight and those held, and
## "complete_s" is the time of the first frame from which nothing was left out. --until_complete: stop at the first
## frame that left nothing out with no compilation in flight or held (or at --seconds). The script can run from outside
## the project (an absolute -s path; with --main-pack an exported game's).

var args := {}
var t0 := 0
var frames: Array = [] # [seconds since loading, ms since the frame before, draws left out, compilations in flight, held]
var last := 0
var stats0 := {}
var skipped_last := 0


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		var kv := a.trim_prefix("--").split("=", true, 1)
		if kv[0] == "set" and kv.size() > 1:
			# --set=<project setting>=<value>, any number of them, before the scene loads
			var sv := kv[1].split("=", true, 1)
			var v: String = sv[1] if sv.size() > 1 else "true"
			ProjectSettings.set_setting(sv[0], (v == "true") if v in ["true", "false"] else (float(v) if v.is_valid_float() else v))
			continue
		args[kv[0]] = kv[1] if kv.size() > 1 else "true"
	if args.has("hold"):
		ProjectSettings.set_setting("rendering/fellow/frame/hold_speculative_pipelines", args["hold"] == "true")
	if args.has("skip"):
		ProjectSettings.set_setting("rendering/fellow/frame/skip_uncompiled_draws", args["skip"] == "true")
	stats0 = RenderingServer.fellow_get_stats()
	skipped_last = int(stats0.get("pipeline_skipped_draws", 0))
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
	var st := RenderingServer.fellow_get_stats()
	var skipped := int(st.get("pipeline_skipped_draws", 0))
	frames.append([snappedf((now - t0) / 1e6, 0.001), snappedf((now - last) / 1000.0, 0.1), skipped - skipped_last,
			int(st.get("pipelines_compiling", -1)), int(st.get("pipelines_held", -1))])
	skipped_last = skipped
	last = now
	var complete: bool = frames[-1][2] == 0 and frames[-1][3] == 0 and frames[-1][4] <= 0
	var done: bool = (args.get("until_complete", "false") == "true" and complete) or (not args.has("until_complete") and frames.size() >= int(args.get("frames", "30")))
	if done or (now - t0) / 1e6 > float(args.get("seconds", "600")):
		var d := {}
		for k in ["cost_pipelines_async", "cost_pipeline_async_usec", "cost_pipelines_sync", "cost_pipeline_sync_usec",
				"cost_pipeline_waits", "cost_pipeline_wait_usec", "cost_shader_variants", "cost_shader_variant_usec",
				"cost_glsl_compiles", "cost_glsl_compile_usec", "cost_glsl_cached", "cost_shader_waits", "cost_shader_wait_usec",
				"cost_shader_creates", "cost_shader_create_usec", "pipeline_ubershader_draws", "pipeline_fallback_draws",
				"pipeline_skipped_draws"]:
			if st.has(k):
				d[k] = st[k] - stats0.get(k, 0)
		# The first frame from which no later frame left a draw out.
		var complete_s := -1.0
		for i in range(frames.size() - 1, -1, -1):
			if frames[i][2] > 0:
				complete_s = frames[i + 1][0] if i + 1 < frames.size() else -1.0
				break
			complete_s = frames[i][0]
		var shown: Array = frames if frames.size() <= 40 else frames.slice(0, 20) + frames.slice(-10)
		print("FIRST_FRAMES ", JSON.stringify({"first_frame_s": frames[0][0], "complete_s": complete_s, "frames_drawn": frames.size(),
			"frames": shown, "hold": ProjectSettings.get_setting("rendering/fellow/frame/hold_speculative_pipelines", null),
			"skip": ProjectSettings.get_setting("rendering/fellow/frame/skip_uncompiled_draws", null), "stats": d,
			"cpus": OS.get_processor_count()}))
		RenderingServer.frame_post_draw.disconnect(_drawn)
		quit()

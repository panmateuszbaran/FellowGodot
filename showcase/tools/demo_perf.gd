extends SceneTree
## Milestone 333: the rooftops' demo played through (rooftops_demo.gd's shots, --demo --demo_quit) at the real frame
## rate, every frame's times recorded: the GPU's (the viewport's measured render time), the render thread's CPU and the
## wall clock between frames, with the shot the frame belongs to. A game is judged by its worst frames as much as by
## its mean: at the end, per shot and for the whole, the median, p95, p99 and the worst, and the hitches — frames whose
## wall time is more than twice the median's (and over 25 ms) — with what each was doing. <dir>/frames.csv keeps every
## frame.
##
##   godot --path showcase --resolution 1920x1080 --disable-vsync -s res://tools/demo_perf.gd -- --out=<dir> \
##       [--demo_from=<shot>] [--demo_only=<shot>] [--set=<setting>=<value>]... [--skip=60] [--frames=<n>]
##       [--warmer_view=<px>] [--stats_dump=<shot>] [--reserve_mb=<n>]
##
## (--set: a project setting for this run, as play_look.gd's. --skip: the first frames left out of the statistics, the
## scene's own start.)
##
## Milestone 333 (b): each frame also notes the pipelines compiled since the one before (RenderingServer's
## RENDERING_INFO_PIPELINE_COMPILATIONS_* counts: a cold cache's first run) and whether the camera cut (the current camera
## changed or moved more than 1.5 m); a hitch is printed when it happens (the engine's messages round it in the log).
## The main thread's process and physics times (Performance's TIME_PROCESS, TIME_PHYSICS_PROCESS: the frame before's) and
## the video memory used go to frames.csv too: a frame whose wall time neither the GPU nor those explain waited elsewhere.
## --cut_images=1,4,12: the frames that many frames after each camera cut saved as <dir>/cut<k>_<shot>_<n>.png (a run for
## looking, not for timing: reading a frame back waits for the GPU).
## --passes=1 with --set=rendering/fellow/profiling/pass_timestamps=true: the GPU's time in each of the engine's passes
## (its RENDER_TIMESTAMP markers), per shot their means and for each hitch the four costliest.

var _out := "user://demo_perf"
var _skip := 60
var _demo: Node
var _vp: RID
var _frames: Array = [] # [frame, shot, gpu ms, cpu ms, wall ms, pipelines compiled, camera cut, top passes, process ms,
		# physics ms, video memory MB, ubershader draws, fallback draws, the sun's virtual shadow pages resident, textures' MB,
		# buffers' MB]
var _uber_last := -1
var _fallback_last := -1
var _last_us := 0
var _frame := 0
var _done := false
var _passes := false
var _max_frames := 0 # --frames=N: quit after N frames (0: at the demo's end)
var _warmer_view := 0 # --warmer_view=N: the scene's FellowPipelineWarmer3D's view_size (0: the scene's)
var _dump_shot := "" # --stats_dump=<shot>: FellowEngine's statistics written around that shot's start
var _reserve_mb := 0 # --reserve_mb=N (diagnostics, milestone 335): a dynamic persistent buffer of N MiB made at frame 120,
		# freed at 122 - whether a block of host-visible device memory made ahead spares a later frame its allocation
var _reserve_rid: RID
var _dump_from := -1
var _dumps := {}
var _prev_stats := {}
var _pass_sum := {} # shot -> {pass name -> ms summed}
var _pass_frames := {} # shot -> frames with timestamps
var _compiled_last := -1
var _cam_last: Camera3D
var _cut_images: Array = [] # frames after a cut to save
var _cut_frame := -1
var _cut_shot := ""
var _cut_count := 0
var _cam_pos_last := Vector3.ZERO
const _COMPILE_INFOS := [RenderingServer.RENDERING_INFO_PIPELINE_COMPILATIONS_CANVAS,
		RenderingServer.RENDERING_INFO_PIPELINE_COMPILATIONS_MESH, RenderingServer.RENDERING_INFO_PIPELINE_COMPILATIONS_SURFACE,
		RenderingServer.RENDERING_INFO_PIPELINE_COMPILATIONS_DRAW, RenderingServer.RENDERING_INFO_PIPELINE_COMPILATIONS_SPECIALIZATION]


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			_out = a.get_slice("=", 1)
		elif a.begins_with("--skip="):
			_skip = int(a.get_slice("=", 1))
		elif a == "--passes=1":
			_passes = true
		elif a.begins_with("--frames="):
			_max_frames = int(a.get_slice("=", 1))
		elif a.begins_with("--warmer_view="):
			_warmer_view = int(a.get_slice("=", 1))
		elif a.begins_with("--stats_dump="):
			_dump_shot = a.get_slice("=", 1)
		elif a.begins_with("--reserve_mb="):
			_reserve_mb = int(a.get_slice("=", 1))
		elif a.begins_with("--cut_images="):
			for n in a.get_slice("=", 1).split(","):
				_cut_images.append(int(n))
		elif a.begins_with("--set="):
			var kv := a.substr(6)
			var value = str_to_var(kv.get_slice("=", 1))
			ProjectSettings.set_setting(kv.get_slice("=", 0), value if value != null else kv.get_slice("=", 1))
	DirAccess.make_dir_recursive_absolute(_out)
	var args := OS.get_cmdline_user_args()
	if not args.has("--demo"):
		push_error("demo_perf: pass --demo (and --demo_quit) to play the demo")
	var sc: Node = (load("res://rooftops/rooftops.tscn") as PackedScene).instantiate()
	var warmer := sc.get_node_or_null("PipelineWarmer")
	if warmer and _warmer_view > 0:
		warmer.set("view_size", _warmer_view)
	root.add_child(sc)
	_demo = sc.get_node_or_null("Demo")
	_vp = root.get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(_vp, true)
	process_frame.connect(_on_frame)


func _on_frame() -> void:
	if _reserve_mb > 0 and (_frame == 120 or _frame == 122):
		var rd := RenderingServer.get_rendering_device()
		if rd and _frame == 120:
			# BUFFER_CREATION_DYNAMIC_PERSISTENT_BIT (1 << 2, not bound): the instance lists' kind of buffer.
			_reserve_rid = rd.storage_buffer_create(_reserve_mb << 20, PackedByteArray(), 0, 1 << 2)
		elif rd and _reserve_rid.is_valid():
			rd.free_rid(_reserve_rid)
			_reserve_rid = RID()
	var now := Time.get_ticks_usec()
	var wall := float(now - _last_us) / 1000.0 if _last_us > 0 else 0.0
	_last_us = now
	var shot_name := "-"
	if _demo:
		var i: int = _demo.get("shot")
		var shots: Array = _demo.get("shots")
		if i >= 0 and i < shots.size():
			shot_name = shots[i]["name"]
	var gpu := RenderingServer.viewport_get_measured_render_time_gpu(_vp)
	var cpu := RenderingServer.viewport_get_measured_render_time_cpu(_vp) + RenderingServer.get_frame_setup_time_cpu()
	var compiled := 0
	for info in _COMPILE_INFOS:
		compiled += RenderingServer.get_rendering_info(info)
	var new_pipelines := compiled - _compiled_last if _compiled_last >= 0 else 0
	_compiled_last = compiled
	var cam := root.get_camera_3d()
	var cut := false
	if cam:
		var pos := cam.global_position
		cut = cam != _cam_last or pos.distance_to(_cam_pos_last) > 1.5
		_cam_last = cam
		_cam_pos_last = pos
	if cut and _frame > 0:
		_cut_frame = _frame
		_cut_shot = shot_name
		_cut_count += 1
	if not _cut_images.is_empty() and _cut_frame >= 0 and _cut_images.has(_frame - _cut_frame):
		var img := root.get_texture().get_image()
		if img:
			img.save_png(_out.path_join("cut%02d_%s_%d.png" % [_cut_count, _cut_shot, _frame - _cut_frame]))
	var top := []
	if _passes and _frame >= _skip:
		var rd := RenderingServer.get_rendering_device()
		var n := rd.get_captured_timestamps_count() if rd else 0
		if n > 1:
			if not _pass_sum.has(shot_name):
				_pass_sum[shot_name] = {}
				_pass_frames[shot_name] = 0
			_pass_frames[shot_name] += 1
			var sums: Dictionary = _pass_sum[shot_name]
			var cur := {}
			for k in range(1, n):
				var pname := rd.get_captured_timestamp_name(k - 1)
				var dt := float(rd.get_captured_timestamp_gpu_time(k) - rd.get_captured_timestamp_gpu_time(k - 1)) / 1e6
				sums[pname] = float(sums.get(pname, 0.0)) + dt
				cur[pname] = float(cur.get(pname, 0.0)) + dt
			var names := cur.keys()
			names.sort_custom(func(a, b): return cur[a] > cur[b])
			for pname in names.slice(0, 4):
				top.append("%s %.1f" % [pname, cur[pname]])
	var proc := Performance.get_monitor(Performance.TIME_PROCESS) * 1000.0
	var phys := Performance.get_monitor(Performance.TIME_PHYSICS_PROCESS) * 1000.0
	var vram := float(RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_VIDEO_MEM_USED)) / 1048576.0
	# FellowEngine's counts of the draws made with the ubershader or another specialization's pipeline while theirs compiled.
	var uber := 0
	var fallback := 0
	var vsm_pages := 0
	if RenderingServer.has_method("fellow_get_stats"):
		var st: Dictionary = RenderingServer.call("fellow_get_stats")
		vsm_pages = int(st.get("shadows_virtual_resident_pages", 0))
		if _dump_shot != "":
			# --stats_dump: the statistics of the frame before the shot and of its first four frames.
			if shot_name == _dump_shot and _dump_from < 0:
				_dump_from = _frame
				_dumps["before"] = _prev_stats
			if _dump_from >= 0 and _frame - _dump_from < 4:
				_dumps["+%d" % (_frame - _dump_from)] = st
			_prev_stats = st
		var u := int(st.get("pipeline_ubershader_draws", 0))
		var fb := int(st.get("pipeline_fallback_draws", 0))
		uber = u - _uber_last if _uber_last >= 0 else 0
		fallback = fb - _fallback_last if _fallback_last >= 0 else 0
		_uber_last = u
		_fallback_last = fb
	var tex_mb := float(RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TEXTURE_MEM_USED)) / 1048576.0
	var buf_mb := float(RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_BUFFER_MEM_USED)) / 1048576.0
	_frames.append([_frame, shot_name, gpu, cpu, wall, new_pipelines, cut, top, proc, phys, vram, uber, fallback, vsm_pages, tex_mb, buf_mb])
	if _frame >= _skip and wall > 40.0:
		print("demo_perf: hitch frame %d %s wall %.1f ms GPU %.1f CPU %.1f process %.1f physics %.1f VRAM %.0f MB, pipelines +%d, ubershader draws %d, fallback draws %d%s %s" % [
				_frame, shot_name, wall, gpu, cpu, proc, phys, vram, new_pipelines, uber, fallback, ", cut" if cut else "", str(top)])
	_frame += 1
	if _max_frames > 0 and _frame >= _max_frames:
		quit()


func _pct(p_sorted: Array, p_q: float) -> float:
	if p_sorted.is_empty():
		return 0.0
	return p_sorted[clampi(int(round(p_q * (p_sorted.size() - 1))), 0, p_sorted.size() - 1)]


func _stats(p_rows: Array) -> Dictionary:
	var g := []
	var c := []
	var w := []
	for r in p_rows:
		g.append(r[2])
		c.append(r[3])
		w.append(r[4])
	g.sort()
	c.sort()
	w.sort()
	var med_w := _pct(w, 0.5)
	var hitches := []
	var pipelines := 0
	var cuts := 0
	for r in p_rows:
		pipelines += r[5]
		cuts += 1 if r[6] else 0
		if r[4] > maxf(2.0 * med_w, 25.0):
			hitches.append(r)
	return {"pipelines": pipelines, "cuts": cuts, "frames": p_rows.size(), "gpu_med": _pct(g, 0.5), "gpu_p95": _pct(g, 0.95), "gpu_p99": _pct(g, 0.99),
			"gpu_max": g.back() if not g.is_empty() else 0.0, "cpu_med": _pct(c, 0.5), "cpu_p99": _pct(c, 0.99),
			"wall_med": med_w, "wall_p99": _pct(w, 0.99), "wall_max": w.back() if not w.is_empty() else 0.0,
			"hitches": hitches.size(), "hitch_frames": hitches.map(func(r): return [r[0], snappedf(r[4], 0.1), snappedf(r[2], 0.01), r[5], r[6], r[7]])}


func _finalize() -> void:
	var f := FileAccess.open(_out.path_join("frames.csv"), FileAccess.WRITE)
	if f:
		f.store_line("frame,shot,gpu_ms,cpu_ms,wall_ms,pipelines,cut,process_ms,physics_ms,vram_mb,ubershader_draws,fallback_draws,vsm_pages,texture_mb,buffer_mb,top_passes")
		for r in _frames:
			f.store_line("%d,%s,%.3f,%.3f,%.3f,%d,%d,%.3f,%.3f,%.0f,%d,%d,%d,%.1f,%.1f,%s" % [r[0], r[1], r[2], r[3], r[4], r[5], 1 if r[6] else 0,
					r[8], r[9], r[10], r[11], r[12], r[13], r[14], r[15], "|".join(PackedStringArray(r[7]))])
	var rows := _frames.slice(_skip)
	var by_shot := {}
	var order := []
	for r in rows:
		if not by_shot.has(r[1]):
			by_shot[r[1]] = []
			order.append(r[1])
		by_shot[r[1]].append(r)
	var summary := {"all": _stats(rows)}
	for s in order:
		summary[s] = _stats(by_shot[s])
	for s in ["all"] + order:
		var st: Dictionary = summary[s]
		print("demo_perf: %-14s %5d frames  GPU med %.2f p95 %.2f p99 %.2f max %.2f  CPU med %.2f p99 %.2f  wall med %.2f p99 %.2f max %.2f  pipelines %d cuts %d hitches %d %s" % [
				s, st.frames, st.gpu_med, st.gpu_p95, st.gpu_p99, st.gpu_max, st.cpu_med, st.cpu_p99, st.wall_med, st.wall_p99,
				st.wall_max, st.pipelines, st.cuts, st.hitches, str(st.hitch_frames.slice(0, 8).map(func(h): return h.slice(0, 5)))])
	for s in order:
		if _pass_sum.has(s) and _pass_frames[s] > 0:
			var sums: Dictionary = _pass_sum[s]
			var names := sums.keys()
			names.sort_custom(func(a, b): return sums[a] > sums[b])
			var parts := PackedStringArray()
			for pname in names.slice(0, 10):
				parts.append("%s %.2f" % [pname, sums[pname] / _pass_frames[s]])
			print("demo_perf: passes %-14s %s" % [s, ", ".join(parts)])
	if RenderingServer.has_method("fellow_get_stats"):
		# Decision 0485: SDFGI's cascades left for a later frame (sdfgi/voxelized_cascades_per_frame).
		var st: Dictionary = RenderingServer.call("fellow_get_stats")
		summary["sdfgi_cascades_deferred"] = int(st.get("sdfgi_cascades_deferred", 0))
		print("demo_perf: SDFGI cascades left for a later frame: %d" % summary["sdfgi_cascades_deferred"])
	if not _dumps.is_empty():
		var df := FileAccess.open(_out.path_join("stats_dump.json"), FileAccess.WRITE)
		if df:
			df.store_string(JSON.stringify(_dumps, " "))
	print("DEMO_PERF " + JSON.stringify(summary))

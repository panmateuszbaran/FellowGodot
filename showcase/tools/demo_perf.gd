extends SceneTree
## Milestone 333: the rooftops' demo played through (rooftops_demo.gd's shots, --demo --demo_quit) at the real frame
## rate, every frame's times recorded: the GPU's (the viewport's measured render time), the render thread's CPU and the
## wall clock between frames, with the shot the frame belongs to. A game is judged by its worst frames as much as by
## its mean: at the end, per shot and for the whole, the median, p95, p99 and the worst, and the hitches — frames whose
## wall time is more than twice the median's (and over 25 ms) — with what each was doing. <dir>/frames.csv keeps every
## frame.
##
##   godot --path showcase --resolution 1920x1080 --disable-vsync -s res://tools/demo_perf.gd -- --out=<dir> \
##       [--demo_from=<shot>] [--demo_only=<shot>] [--set=<setting>=<value>]... [--skip=60]
##
## (--set: a project setting for this run, as play_look.gd's. --skip: the first frames left out of the statistics, the
## scene's own start.)

var _out := "user://demo_perf"
var _skip := 60
var _demo: Node
var _vp: RID
var _frames: Array = [] # [frame, shot, gpu ms, cpu ms, wall ms]
var _last_us := 0
var _frame := 0
var _done := false


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			_out = a.get_slice("=", 1)
		elif a.begins_with("--skip="):
			_skip = int(a.get_slice("=", 1))
		elif a.begins_with("--set="):
			var kv := a.substr(6)
			var value = str_to_var(kv.get_slice("=", 1))
			ProjectSettings.set_setting(kv.get_slice("=", 0), value if value != null else kv.get_slice("=", 1))
	DirAccess.make_dir_recursive_absolute(_out)
	var args := OS.get_cmdline_user_args()
	if not args.has("--demo"):
		push_error("demo_perf: pass --demo (and --demo_quit) to play the demo")
	var sc: Node = (load("res://rooftops/rooftops.tscn") as PackedScene).instantiate()
	root.add_child(sc)
	_demo = sc.get_node_or_null("Demo")
	_vp = root.get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(_vp, true)
	process_frame.connect(_on_frame)


func _on_frame() -> void:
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
	_frames.append([_frame, shot_name, gpu, cpu, wall])
	_frame += 1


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
	for r in p_rows:
		if r[4] > maxf(2.0 * med_w, 25.0):
			hitches.append(r)
	return {"frames": p_rows.size(), "gpu_med": _pct(g, 0.5), "gpu_p95": _pct(g, 0.95), "gpu_p99": _pct(g, 0.99),
			"gpu_max": g.back() if not g.is_empty() else 0.0, "cpu_med": _pct(c, 0.5), "cpu_p99": _pct(c, 0.99),
			"wall_med": med_w, "wall_p99": _pct(w, 0.99), "wall_max": w.back() if not w.is_empty() else 0.0,
			"hitches": hitches.size(), "hitch_frames": hitches.map(func(r): return [r[0], snappedf(r[4], 0.1), snappedf(r[2], 0.01)])}


func _finalize() -> void:
	var f := FileAccess.open(_out.path_join("frames.csv"), FileAccess.WRITE)
	if f:
		f.store_line("frame,shot,gpu_ms,cpu_ms,wall_ms")
		for r in _frames:
			f.store_line("%d,%s,%.3f,%.3f,%.3f" % r)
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
		print("demo_perf: %-14s %5d frames  GPU med %.2f p95 %.2f p99 %.2f max %.2f  CPU med %.2f p99 %.2f  wall med %.2f p99 %.2f max %.2f  hitches %d %s" % [
				s, st.frames, st.gpu_med, st.gpu_p95, st.gpu_p99, st.gpu_max, st.cpu_med, st.cpu_p99, st.wall_med, st.wall_p99,
				st.wall_max, st.hitches, str(st.hitch_frames.slice(0, 8))])
	print("DEMO_PERF " + JSON.stringify(summary))

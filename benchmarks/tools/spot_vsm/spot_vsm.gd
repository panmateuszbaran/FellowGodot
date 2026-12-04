extends SceneTree
# FellowEngine's spot light shadow lab (milestone 308, decision 0459): a spot light's shadow of thin casters (a fence of
# 3 cm slats, a lattice of 2 cm bars, thin poles, a box, a ball) through the shadow atlas (stock: 1024 texels a side by
# default), through the light's virtual map, and through the atlas at 8192 (a 16384 atlas, one shadow per quadrant: the
# reference). Saves the frame after --frames frames and prints the virtual maps' counters.
#   godot --path benchmarks/tools/spot_vsm -s spot_vsm.gd -- --mode=stock|vsm|ref|ball --view=wide|fence|lattice|far|seam
#         [--frames=40] [--soft=1: the light sized 0.2 m] [--move=1: the ball moves] [--two=1: a second spot light]
#         [--energy=<multiplier>] [--omni=1: an omni light 3.2 m over the floor in place of the spot light, and a row of poles whose shadows
#         cross its cube's faces (milestone 309, decision 0460; --view=seam looks at them)]
#         --out=<png> [--perf=<frames>: the viewport's mean GPU time over that many frames after --frames, printed]
#         [--orbit=1: the ball circles over the lattice, a dynamic caster in the light every frame (milestone 312)]
#         [--movelight=1: the light wanders by a few centimetres every frame, as a fire's light (milestone 312)]
#         [--region=<pages>: shadows/virtual/local_dynamic_region (milestone 312)]
#         [--contact=1: post/contact_shadows/local_lights, the lights' contact shadows (milestone 313)]
#         [--taa=1: the viewport's TAA on (milestone 314)] [--halftaps=0: shadows/virtual/soft_half_taps_temporal off]
#         [--crowd=<n>: n people-sized boxes swaying round the light's foot, dynamic casters in its maps (milestone 314)]
#         [--far=<n>: n small boxes bobbing 30-60 m away, dynamic casters out of every light's range]
#         (with --perf: the maps' update and the render thread's time averaged too, "CPU update_usec_mean=")
# --mode=ball (milestone 310, decision 0461): the soft shadows' reference — 64 lights without a size spread through the
# light's ball (radius 0.2 m), each 1/64 of its energy, their shadows from the atlas (16384, 64 shadows of 2048). With
# --omni=1 the omni lights' paraboloids lose much of the lattice's 2 cm bars at 2048 texels: compare shadow factors (an
# arm over the same arm with --noshadow=1) with --ballspot=1 instead — 64 spot lights pointing down from the omni light's
# ball (75 degree cones), whose atlas maps keep the bars (--batch=0|1: every other light, through the virtual maps, for a
# second reference: the two halves added less --nolight=1's picture); --downspot=1: one sized spot light pointing down
# from the omni light's place.
var _frames := 0
var _out := ""
var _n := 40
var _mode := "stock"
var _move := false
var _two := false
var _omni := false
var _ballspot := false
var _downspot := false
var _noshadow := false
var _batch := -1
var _nolight := false
var _perf := 0 # (milestone 312: frames whose GPU time is averaged after --frames)
var _crowd_n := 0
var _far_n := 0
var _orbit := false
var _movelight := false
var _lamp: Node3D
var _lamp_base := Vector3.ZERO
var _gpu_sum := 0.0
var _gpu_n := 0
var _energy := 1.0 # (a multiplier: --energy=0.25 keeps the floor under the omni light below white)
var _ball: MeshInstance3D
var _crowd: Array = [] # [Node3D, base position, phase]
var _upd_sum := 0.0
var _cpu_sum := 0.0
func _init() -> void:
	var view := "wide"
	var soft := false
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			_out = a.substr(6)
		elif a.begins_with("--mode="):
			_mode = a.substr(7)
		elif a.begins_with("--view="):
			view = a.substr(7)
		elif a.begins_with("--perf="):
			_perf = int(a.substr(7))
		elif a == "--orbit=1":
			_orbit = true
		elif a == "--movelight=1":
			_movelight = true
		elif a == "--taa=1":
			get_root().use_taa = true
		elif a == "--halftaps=0":
			ProjectSettings.set_setting("rendering/fellow/shadows/virtual/soft_half_taps_temporal", false)
		elif a == "--contact=1":
			ProjectSettings.set_setting("rendering/fellow/post/contact_shadows/local_lights", true)
		elif a.begins_with("--crowd="):
			_crowd_n = int(a.substr(8))
		elif a.begins_with("--far="):
			_far_n = int(a.substr(6))
		elif a.begins_with("--region="):
			ProjectSettings.set_setting("rendering/fellow/shadows/virtual/local_dynamic_region", int(a.substr(9)))
		elif a.begins_with("--frames="):
			_n = int(a.substr(9))
		elif a == "--soft=1":
			soft = true
		elif a == "--move=1":
			_move = true
		elif a == "--two=1":
			_two = true
		elif a == "--omni=1":
			_omni = true
		elif a == "--ballspot=1":
			_ballspot = true
		elif a == "--downspot=1":
			_downspot = true
		elif a == "--noshadow=1":
			_noshadow = true
		elif a.begins_with("--batch="):
			_batch = int(a.substr(8))
		elif a == "--nolight=1":
			_nolight = true
		elif a.begins_with("--energy="):
			_energy = float(a.substr(9))
	ProjectSettings.set_setting("rendering/fellow/shadows/virtual/local_lights", _mode == "vsm")
	if _mode == "ref":
		get_root().positional_shadow_atlas_size = 16384
		get_root().set_positional_shadow_atlas_quadrant_subdiv(0, Viewport.SHADOW_ATLAS_QUADRANT_SUBDIV_1)
	if _mode == "ball":
		get_root().positional_shadow_atlas_size = 16384
		for q in 4:
			get_root().set_positional_shadow_atlas_quadrant_subdiv(q, Viewport.SHADOW_ATLAS_QUADRANT_SUBDIV_16)
	var root3d := Node3D.new()
	get_root().add_child(root3d)
	var env := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_COLOR
	e.background_color = Color(0.02, 0.02, 0.025)
	e.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	e.ambient_light_color = Color(0.05, 0.05, 0.05)
	e.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	env.environment = e
	root3d.add_child(env)
	var fm := StandardMaterial3D.new()
	fm.albedo_color = Color(0.7, 0.7, 0.7)
	fm.roughness = 0.9
	var floor_m := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(30, 30)
	floor_m.mesh = pm
	floor_m.material_override = fm
	root3d.add_child(floor_m)
	var cm := StandardMaterial3D.new()
	cm.albedo_color = Color(0.5, 0.35, 0.25)
	cm.roughness = 0.8
	# A fence of 3 cm slats, 3 cm apart, at z = 0 (x -1.5..1.5), 1 m tall.
	for i in 50:
		_box(root3d, cm, Vector3(-1.5 + i * 0.06, 0.6, 0.0), Vector3(0.03, 1.0, 0.02))
	_box(root3d, cm, Vector3(0, 1.12, 0.0), Vector3(3.1, 0.04, 0.04))
	# A lattice of 2 cm bars 0.1 m apart, 1.2 m up, at z = -3.
	for i in 21:
		_box(root3d, cm, Vector3(-1.0 + i * 0.1, 1.2, -3.0), Vector3(0.02, 0.02, 2.0))
		_box(root3d, cm, Vector3(0.0, 1.2, -4.0 + i * 0.1), Vector3(2.0, 0.02, 0.02))
	# Thin poles far off (z = -8), and a ball and a box on the floor.
	for i in 6:
		_box(root3d, cm, Vector3(-2.5 + i * 1.0, 0.75, -8.0), Vector3(0.04, 1.5, 0.04))
	if _omni:
		for i in 7:
			_box(root3d, cm, Vector3(-1.2 + i * 0.6, 0.9, -4.4), Vector3(0.05, 1.8, 0.05))
	var ball := MeshInstance3D.new()
	var sm := SphereMesh.new()
	sm.radius = 0.3
	sm.height = 0.6
	ball.mesh = sm
	ball.material_override = cm
	ball.position = Vector3(2.5, 0.3, -1.5)
	root3d.add_child(ball)
	_ball = ball
	_box(root3d, cm, Vector3(-2.5, 0.25, -1.5), Vector3(0.5, 0.5, 0.5))
	# (milestone 314: people-sized boxes round the light's foot, small ones far off; moved every frame)
	for i in _crowd_n:
		var a := i * 2.399963
		var r := 1.0 + 2.5 * fposmod(i * 0.618034, 1.0)
		var b := _box(root3d, cm, Vector3(0.4 + r * cos(a), 0.85, -1.6 + r * sin(a)), Vector3(0.45, 1.7, 0.3))
		_crowd.append([b, b.position, i * 0.37])
	for i in _far_n:
		var a := i * 2.399963
		var r := 30.0 + 30.0 * fposmod(i * 0.618034, 1.0)
		var b := _box(root3d, cm, Vector3(r * cos(a), 0.5, r * sin(a)), Vector3(0.4, 0.4, 0.4))
		_crowd.append([b, b.position, i * 0.37])
	var count := 64 if (_mode == "ball" or _ballspot) and not _downspot else 1
	if _nolight:
		count = 0
	for k in count:
		if _batch >= 0 and (k % 2) != _batch:
			continue
		# (the ball's points: radii decorrelated from the directions' index, as decision 0456's reference)
		var off := Vector3.ZERO
		if count > 1:
			var r := 0.2 * pow(fposmod((k + 0.5) * 0.6180339887, 1.0), 1.0 / 3.0)
			var zz := 1.0 - 2.0 * (k + 0.5) / count
			var ph := k * 2.399963 * 7.0
			var rr := sqrt(max(0.0, 1.0 - zz * zz))
			off = Vector3(rr * cos(ph), zz, rr * sin(ph)) * r
		if _ballspot or _downspot:
			var bl := SpotLight3D.new()
			bl.light_size = 0.2 if _downspot else 0.0
			bl.spot_range = 14.0
			bl.spot_angle = 75.0
			bl.spot_attenuation = 0.0
			bl.light_energy = 4.0 * _energy / count
			bl.shadow_enabled = not _noshadow
			root3d.add_child(bl)
			bl.look_at_from_position(Vector3(0.4, 3.2, -1.6) + off, Vector3(0.4, 0.0, -1.6) + off, Vector3(0, 0, -1))
		elif _omni:
			var ol := OmniLight3D.new()
			ol.omni_range = 14.0
			ol.omni_attenuation = 0.5
			ol.light_energy = 4.0 * _energy / count
			ol.shadow_enabled = not _noshadow
			ol.light_size = 0.2 if (soft and count == 1) else 0.0
			ol.position = Vector3(0.4, 3.2, -1.6) + off
			root3d.add_child(ol)
			_lamp = ol
		else:
			var sl := SpotLight3D.new()
			sl.spot_range = 20.0
			sl.spot_angle = 50.0
			sl.spot_attenuation = 0.5
			sl.light_energy = 6.0 * _energy / count
			sl.shadow_enabled = true
			sl.light_size = 0.2 if (soft and count == 1) else 0.0
			root3d.add_child(sl)
			sl.look_at_from_position(Vector3(0.3, 6.0, 4.0) + off, Vector3(0, 0, -3.0) + off)
			_lamp = sl
	if _two:
		var s2 := SpotLight3D.new()
		s2.spot_range = 20.0
		s2.spot_angle = 35.0
		s2.light_energy = 4.0
		s2.light_color = Color(0.6, 0.8, 1.0)
		s2.shadow_enabled = true
		root3d.add_child(s2)
		s2.look_at_from_position(Vector3(-5.0, 4.0, -1.0), Vector3(0, 0, -2.5))
	var cam := Camera3D.new()
	root3d.add_child(cam)
	cam.fov = 60
	match view:
		"wide":
			cam.look_at_from_position(Vector3(0, 5.0, 7.0), Vector3(0, 0, -3.0))
		"fence":
			cam.look_at_from_position(Vector3(0.2, 1.4, -0.6), Vector3(0.0, 0.0, -1.6))
		"lattice":
			cam.look_at_from_position(Vector3(0.5, 1.0, -2.0), Vector3(0.0, 0.0, -4.6))
		"seam":
			cam.look_at_from_position(Vector3(-1.5, 3.5, -2.0), Vector3(0.4, 0.0, -5.6))
		"far":
			cam.look_at_from_position(Vector3(0, 1.6, -4.5), Vector3(0, 0, -10.5))
func _box(p_parent: Node3D, p_mat: Material, p_pos: Vector3, p_size: Vector3) -> MeshInstance3D:
	var b := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = p_size
	b.mesh = bm
	b.material_override = p_mat
	b.position = p_pos
	p_parent.add_child(b)
	return b
func _process(_d: float) -> bool:
	_frames += 1
	if _move:
		_ball.position = Vector3(2.5 - 0.05 * _frames, 1.0, -1.5)
	elif _orbit:
		_ball.position = Vector3(1.5 * cos(0.05 * _frames), 1.0, -1.5 + 1.5 * sin(0.05 * _frames))
	for c in _crowd:
		var t: float = _frames * 0.05 + c[2]
		(c[0] as Node3D).position = (c[1] as Vector3) + Vector3(0.05 * sin(t), 0.0, 0.05 * cos(t * 1.3))
		(c[0] as Node3D).rotation.y = 0.3 * sin(t * 0.7)
	if _movelight and _lamp:
		if _frames == 1:
			_lamp_base = _lamp.position
		_lamp.position = _lamp_base + Vector3(0.03 * sin(_frames * 0.7), 0.02 * sin(_frames * 1.3), 0.03 * cos(_frames * 0.9))
	if _frames == 2:
		RenderingServer.viewport_set_measure_render_time(get_root().get_viewport_rid(), true)
	if _perf > 0 and _frames > _n:
		# (--perf=N: the viewport's GPU time over N frames after --frames, then the picture)
		_gpu_sum += RenderingServer.viewport_get_measured_render_time_gpu(get_root().get_viewport_rid())
		_cpu_sum += RenderingServer.viewport_get_measured_render_time_cpu(get_root().get_viewport_rid())
		_upd_sum += float(RenderingServer.fellow_get_stats().get("shadows_virtual_local_update_usec", 0))
		_gpu_n += 1
		if _gpu_n < _perf:
			return false
		print("PERF frames=%d gpu_ms_mean=%.4f" % [_gpu_n, _gpu_sum / _gpu_n])
		print("CPU update_usec_mean=%.1f render_cpu_ms_mean=%.4f" % [_upd_sum / _gpu_n, _cpu_sum / _gpu_n])
	if _frames == _n + _perf:
		var st: Dictionary = RenderingServer.fellow_get_stats()
		print("STATS maps=", st.get("shadows_virtual_local_maps"), " resident=", st.get("shadows_virtual_local_resident_pages"), " drawn=", st.get("shadows_virtual_local_drawn_pages"), " passes=", st.get("shadows_virtual_local_passes"), " requested=", st.get("shadows_virtual_local_requested_pages"), " draws=", st.get("shadows_virtual_local_draws"), " update_usec=", st.get("shadows_virtual_local_update_usec"), " static_drawn=", st.get("shadows_virtual_local_drawn_static", 0), " remade=", st.get("shadows_virtual_local_remade", 0), " static_draws=", st.get("shadows_virtual_local_static_draws", 0), " dynamic_draws=", st.get("shadows_virtual_local_dynamic_draws", 0), " movers=", st.get("shadows_virtual_local_movers", 0))
		get_root().get_texture().get_image().save_png(_out)
		return true
	return false

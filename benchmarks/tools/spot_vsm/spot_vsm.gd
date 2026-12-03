extends SceneTree
# FellowEngine's spot light shadow lab (milestone 308, decision 0459): a spot light's shadow of thin casters (a fence of
# 3 cm slats, a lattice of 2 cm bars, thin poles, a box, a ball) through the shadow atlas (stock: 1024 texels a side by
# default), through the light's virtual map, and through the atlas at 8192 (a 16384 atlas, one shadow per quadrant: the
# reference). Saves the frame after --frames frames and prints the virtual maps' counters.
#   godot --path benchmarks/tools/spot_vsm -s spot_vsm.gd -- --mode=stock|vsm|ref --view=wide|fence|lattice|far|seam
#         [--frames=40] [--soft=1: the light sized 0.2 m] [--move=1: the ball moves] [--two=1: a second spot light]
#         [--omni=1: an omni light 3.2 m over the floor in place of the spot light, and a row of poles whose shadows
#         cross its cube's faces (milestone 309, decision 0460; --view=seam looks at them)]
#         --out=<png>
var _frames := 0
var _out := ""
var _n := 40
var _mode := "stock"
var _move := false
var _two := false
var _omni := false
var _ball: MeshInstance3D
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
	ProjectSettings.set_setting("rendering/fellow/shadows/virtual/local_lights", _mode == "vsm")
	if _mode == "ref":
		get_root().positional_shadow_atlas_size = 16384
		get_root().set_positional_shadow_atlas_quadrant_subdiv(0, Viewport.SHADOW_ATLAS_QUADRANT_SUBDIV_1)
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
	if _omni:
		var ol := OmniLight3D.new()
		ol.omni_range = 14.0
		ol.omni_attenuation = 0.5
		ol.light_energy = 4.0
		ol.shadow_enabled = true
		ol.light_size = 0.2 if soft else 0.0
		ol.position = Vector3(0.4, 3.2, -1.6)
		root3d.add_child(ol)
	else:
		var sl := SpotLight3D.new()
		sl.spot_range = 20.0
		sl.spot_angle = 50.0
		sl.spot_attenuation = 0.5
		sl.light_energy = 6.0
		sl.shadow_enabled = true
		sl.light_size = 0.2 if soft else 0.0
		root3d.add_child(sl)
		sl.look_at_from_position(Vector3(0.3, 6.0, 4.0), Vector3(0, 0, -3.0))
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
func _box(p_parent: Node3D, p_mat: Material, p_pos: Vector3, p_size: Vector3) -> void:
	var b := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = p_size
	b.mesh = bm
	b.material_override = p_mat
	b.position = p_pos
	p_parent.add_child(b)
func _process(_d: float) -> bool:
	_frames += 1
	if _move:
		_ball.position = Vector3(2.5 - 0.05 * _frames, 1.0, -1.5)
	if _frames == _n:
		var st: Dictionary = RenderingServer.fellow_get_stats()
		print("STATS maps=", st.get("shadows_virtual_local_maps"), " resident=", st.get("shadows_virtual_local_resident_pages"), " drawn=", st.get("shadows_virtual_local_drawn_pages"), " passes=", st.get("shadows_virtual_local_passes"), " requested=", st.get("shadows_virtual_local_requested_pages"), " draws=", st.get("shadows_virtual_local_draws"), " update_usec=", st.get("shadows_virtual_local_update_usec"))
		get_root().get_texture().get_image().save_png(_out)
		return true
	return false

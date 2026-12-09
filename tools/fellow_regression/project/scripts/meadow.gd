extends Node3D
## FellowEngine's image regression suite: plants in FellowEngine's wind and pushed aside (milestone 358, decision 0515)
## — a MultiMesh meadow of grass clumps whose material bends in the wind (`fellow_wind`: decision 0125), a few bushes
## (WIND_BEND 0.3) and a tree (0.05), a FellowWind3D, and two balls with a FellowFoliagePusher3D each: one standing in
## the grass, one rolling through it (the grass behind it standing up again over its trail).

var _rolling: Node3D
var _t := 0.0


func _mat(p_color: Color, p_height: float, p_bend: float, p_cull := true) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = p_color
	m.roughness = 0.9
	if not p_cull:
		m.cull_mode = BaseMaterial3D.CULL_DISABLED
	m.set("wind", true)
	m.set("wind_height", p_height)
	m.set("wind_bend", p_bend)
	m.set("wind_sheen", 0.5)
	return m


# A clump of thin curved blades about the origin, 0.45 m tall.
func _clump() -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var rng := RandomNumberGenerator.new()
	rng.seed = 11
	for i in 9:
		var a := rng.randf() * TAU
		var at := Vector3(cos(a), 0, sin(a)) * rng.randf_range(0.0, 0.06)
		var out := Vector3(cos(a + 0.4), 0, sin(a + 0.4))
		var side := Vector3(-out.z, 0, out.x) * 0.012
		var h := rng.randf_range(0.32, 0.45)
		var lean := rng.randf_range(0.05, 0.15)
		var prev_l := at - side
		var prev_r := at + side
		for k in range(1, 5):
			var t := k / 4.0
			var c := at + Vector3(0, h * t, 0) + out * (lean * t * t)
			var wd := 1.0 - t * 0.85
			var l := c - side * wd
			var r := c + side * wd
			var n := (Vector3.UP + out * 0.4).normalized()
			for v in [prev_l, prev_r, r, prev_l, r, l]:
				st.set_normal(n)
				st.add_vertex(v)
			prev_l = l
			prev_r = r
	return st.commit()


func _ball(p_pos: Vector3) -> Node3D:
	var b := MeshInstance3D.new()
	var s := SphereMesh.new()
	s.radius = 0.35
	s.height = 0.7
	var m := StandardMaterial3D.new()
	m.albedo_color = Color(0.75, 0.72, 0.68)
	s.material = m
	b.mesh = s
	b.position = p_pos
	add_child(b)
	var p := FellowFoliagePusher3D.new()
	p.radius = 0.45
	p.trail = 0.4
	b.add_child(p)
	return b


func _ready() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.55, 0.68, 0.82)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.45, 0.5, 0.55)
	env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, 30, 0)
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 25.0
	add_child(sun)

	var ground := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(30, 30)
	var gm := StandardMaterial3D.new()
	gm.albedo_color = Color(0.32, 0.25, 0.16)
	gm.roughness = 1.0
	plane.material = gm
	ground.mesh = plane
	add_child(ground)

	var clump := _clump()
	clump.surface_set_material(0, _mat(Color(0.32, 0.55, 0.2), 0.45, 1.0, false))
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.mesh = clump
	var per_side := 50
	mm.instance_count = per_side * per_side
	var rng := RandomNumberGenerator.new()
	rng.seed = 5
	var step := 8.0 / per_side
	for z in per_side:
		for x in per_side:
			var p := Vector3((x + rng.randf()) * step - 4.0, 0.0, (z + rng.randf()) * step - 4.0)
			var b := Basis(Vector3.UP, rng.randf() * TAU).scaled(Vector3.ONE * rng.randf_range(0.8, 1.2))
			mm.set_instance_transform(z * per_side + x, Transform3D(b, p))
	var mmi := MultiMeshInstance3D.new()
	mmi.multimesh = mm
	add_child(mmi)

	# Bushes (bend 0.3: pushed wholly) and a tree (0.05: not pushed), one bush beside the standing ball.
	for at in [Vector3(-2.2, 0, -1.0), Vector3(1.0, 0, 0.55), Vector3(2.6, 0, -2.0)]:
		var bush := MeshInstance3D.new()
		var sm := SphereMesh.new()
		sm.radius = 0.45
		sm.height = 0.9
		sm.material = _mat(Color(0.2, 0.42, 0.18), 0.9, 0.3)
		bush.mesh = _lifted(sm, 0.45) # (the plant's origin at its foot)
		bush.position = at
		add_child(bush)
	var tree := MeshInstance3D.new()
	var cm := CylinderMesh.new()
	cm.top_radius = 0.0
	cm.bottom_radius = 0.9
	cm.height = 4.0
	cm.material = _mat(Color(0.12, 0.3, 0.12), 4.0, 0.05)
	tree.mesh = _lifted(cm, 2.0)
	tree.position = Vector3(-1.2, 0, -3.2)
	add_child(tree)

	var wind := FellowWind3D.new()
	wind.speed = 4.0
	wind.rotation_degrees = Vector3(0, 30, 0)
	add_child(wind)

	_ball(Vector3(0.6, 0.35, 0.6))
	_rolling = _ball(Vector3(-2.5, 0.35, -0.6))


# The primitive's mesh moved up by p_up (its foot at the origin, as the wind's plants stand).
func _lifted(p_mesh: PrimitiveMesh, p_up: float) -> ArrayMesh:
	var arrays := p_mesh.get_mesh_arrays()
	var v: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	for i in v.size():
		v[i].y += p_up
	arrays[Mesh.ARRAY_VERTEX] = v
	var m := ArrayMesh.new()
	m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	m.surface_set_material(0, p_mesh.material)
	return m


func _process(p_delta: float) -> void:
	# (by the frames' fixed step: the same place at the same frame)
	_t += p_delta
	_rolling.position.x = -2.5 + 2.0 * _t
	_rolling.rotation.z = -_rolling.position.x / 0.35

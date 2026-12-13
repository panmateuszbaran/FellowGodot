extends Node3D
## FellowEngine's image regression suite: a street at night lit by 22 shadowed lights (milestone 415, decision 0572) —
## FellowBench's Lights Lab (its road, façades, metal columns and kiosks) with only its shadowed omni and spot lights,
## seen from its "lights_low" camera. Their 22 shadows share the shadow atlas, so each map is coarse: on Compatibility
## the column 8 m ahead, lit head-on by a spot light 11 m away, shadowed itself in bands with stock's spot shadow bias
## (shadows/compatibility_spot_bias).

const STREET_LENGTH := 240.0
const STREET_WIDTH := 16.0


func _mat(albedo: Color, roughness := 0.6, metallic := 0.0) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = albedo
	m.roughness = roughness
	m.metallic = metallic
	return m


func _box(size: Vector3, pos: Vector3, mat: Material) -> void:
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = size
	mi.mesh = bm
	mi.position = pos
	mi.material_override = mat
	add_child(mi)


func _ready() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.01, 0.012, 0.02)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.05, 0.05, 0.07)
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)
	var ground := _mat(Color(0.35, 0.35, 0.37), 0.35)
	var wall := _mat(Color(0.6, 0.55, 0.5), 0.8)
	var metal := _mat(Color(0.8, 0.8, 0.85), 0.25, 1.0)
	_box(Vector3(STREET_WIDTH, 0.2, STREET_LENGTH), Vector3(0, -0.1, -STREET_LENGTH * 0.5 + 10.0), ground)
	var z := 10.0
	var i := 0
	while z > -STREET_LENGTH + 10.0:
		var depth := 8.0 + float(i % 3) * 3.0
		var height := 6.0 + float((i * 7) % 5) * 2.5
		for side in [-1.0, 1.0]:
			_box(Vector3(4.0, height, depth), Vector3(side * (STREET_WIDTH * 0.5 + 2.0), height * 0.5, z - depth * 0.5), wall)
		z -= depth + (2.0 if i % 4 == 3 else 0.0)
		i += 1
	for k in 40:
		var pz := 6.0 - float(k) * 6.0
		var px := -5.0 if k % 2 == 0 else 5.0
		_box(Vector3(0.5, 4.0, 0.5), Vector3(px, 2.0, pz), metal)
		if k % 5 == 2:
			_box(Vector3(2.0, 2.5, 2.0), Vector3(-px * 0.4, 1.25, pz - 3.0), wall)
	var h := 12345
	for k in 192:
		h = (h * 1103515245 + 12345) & 0x7fffffff
		var u := float(h % 1000) / 1000.0
		if k % 12 != 0:
			continue
		var l := OmniLight3D.new()
		l.position = Vector3((u - 0.5) * (STREET_WIDTH - 2.0), 0.6 + float(k % 4) * 1.3, 8.0 - float(k) / 192.0 * (STREET_LENGTH - 16.0))
		l.omni_range = 3.0 + float(k % 7) * 1.8
		l.light_energy = 1.5 + float(k % 3)
		l.light_color = Color.from_hsv(fmod(u * 3.7, 1.0), 0.45, 1.0)
		l.shadow_enabled = true
		add_child(l)
	for k in 48:
		if k % 8 != 1:
			continue
		var l := SpotLight3D.new()
		var side := -1.0 if k % 2 == 0 else 1.0
		l.position = Vector3(side * 6.0, 5.0, 4.0 - float(k) / 48.0 * (STREET_LENGTH - 20.0))
		match k % 4:
			0:
				l.rotation_degrees = Vector3(-90.0, 0.0, 0.0)
				l.spot_angle = 35.0
			1:
				l.rotation_degrees = Vector3(-15.0, 0.0, 0.0)
				l.spot_angle = 25.0
			2:
				l.rotation_degrees = Vector3(-15.0, 180.0, 0.0)
				l.spot_angle = 25.0
			3:
				l.rotation_degrees = Vector3(-60.0, 90.0 * side, 0.0)
				l.spot_angle = 75.0
		l.spot_range = 8.0 + float(k % 5) * 3.0
		l.light_energy = 3.0
		l.shadow_enabled = true
		add_child(l)

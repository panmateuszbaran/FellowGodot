extends Node3D
## FellowEngine's image regression suite: a street at night lit by many lights (milestone 414, decision 0571) — 128 omni
## and 32 spot lights along a 96 m street whose road and two façades are one mesh each, as FellowBench's Lights Lab. Five
## of the lights have shadows; one lights the second render layer only (a box on it). Stock Compatibility draws 32 lights
## of each kind a frame and 8 on an object, the nearest its centre: the road and the façades get those down the street.
## Forward+ draws them all; so does Compatibility with lights/compatibility_light_grid.

const LENGTH := 96.0
const WIDTH := 10.0
const OMNI := 128
const SPOT := 32

## Milestone 416 (decision 0573): `many_lights_fog` turns on the environment's volumetric fog, which the lights light.
@export var fog := false


func _box(p_mat: Material, p_pos: Vector3, p_size: Vector3) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = p_size
	mi.mesh = bm
	mi.material_override = p_mat
	mi.position = p_pos
	add_child(mi)
	return mi


func _ready() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.02, 0.02, 0.04)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.03, 0.03, 0.04)
	if fog:
		env.volumetric_fog_enabled = true
		env.volumetric_fog_density = 0.03
		env.volumetric_fog_length = 64.0
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)

	var road := StandardMaterial3D.new()
	road.albedo_color = Color(0.45, 0.45, 0.47)
	road.roughness = 0.6
	var wall := StandardMaterial3D.new()
	wall.albedo_color = Color(0.62, 0.58, 0.52)
	wall.roughness = 0.85
	var stone := StandardMaterial3D.new()
	stone.albedo_color = Color(0.55, 0.55, 0.6)
	stone.roughness = 0.4
	stone.metallic = 0.2

	# The road and the façades, one mesh each.
	_box(road, Vector3(0, -0.1, -LENGTH * 0.5 + 6.0), Vector3(WIDTH, 0.2, LENGTH))
	for side in [-1.0, 1.0]:
		_box(wall, Vector3(side * (WIDTH * 0.5 + 0.25), 4.0, -LENGTH * 0.5 + 6.0), Vector3(0.5, 8.0, LENGTH))
	# Posts and blocks along it.
	for k in 16:
		var z := 2.0 - float(k) * 6.0
		_box(stone, Vector3(-2.5 if k % 2 == 0 else 2.5, 0.75, z), Vector3(0.6, 1.5, 0.6))
	var layered := _box(stone, Vector3(0.0, 0.5, -3.0), Vector3(1.0, 1.0, 1.0))
	layered.layers = 2

	for k in OMNI:
		var l := OmniLight3D.new()
		var side := -1.0 if k % 2 == 0 else 1.0
		var z := 4.0 - float(k) * (LENGTH / float(OMNI))
		var x := side * (1.0 + float((k * 7) % 5) * 0.8)
		l.position = Vector3(x, 0.4 + float((k * 3) % 4) * 0.7, z)
		l.light_color = Color.from_hsv(fmod(float(k) * 0.137, 1.0), 0.65, 1.0)
		l.omni_range = 2.5 + float(k % 5) * 0.9
		l.light_energy = 1.2 + float(k % 3) * 0.6
		l.shadow_enabled = k == 3 or k == 10 or k == 17
		add_child(l)

	for k in SPOT:
		var l := SpotLight3D.new()
		var side := -1.0 if k % 2 == 0 else 1.0
		var z := 1.0 - float(k) * (LENGTH / float(SPOT))
		l.position = Vector3(side * (WIDTH * 0.5 - 0.3), 5.5, z)
		l.rotation = Vector3(deg_to_rad(-60.0), deg_to_rad(90.0 * side), 0.0)
		l.light_color = Color.from_hsv(fmod(0.08 + float(k) * 0.29, 1.0), 0.35, 1.0)
		l.spot_range = 9.0
		l.spot_angle = 35.0
		l.light_energy = 3.0
		l.shadow_enabled = k == 1 or k == 4
		add_child(l)

	# A light of the second layer only.
	var masked := OmniLight3D.new()
	masked.position = Vector3(0.0, 1.6, -1.8)
	masked.light_color = Color(1.0, 0.2, 0.1)
	masked.omni_range = 3.0
	masked.light_energy = 4.0
	masked.light_cull_mask = 2
	add_child(masked)

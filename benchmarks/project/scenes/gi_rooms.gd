extends "res://bench/scene_base.gd"
## GI ROOMS (built in code, static; milestone 328): small rooms and thin walls, where a voxel GI is coarse.
##
## * Two small rooms (2.5 x 2.6 x 3 m inside) side by side, exterior walls 15 cm, the partition between them 10 cm, a
##   15 cm ceiling slab: the first lit through a window by the sun (its patch on the floor lights the room; its left wall
##   red), the second with no window, lit only through a doorway in the partition — its light should come round the
##   door's edge, none through the partition.
## * A closet (1.5 x 2.2 x 1.5 m inside) of 5 cm boards, sealed, in the sun: inside, any light is a leak.
## * A corridor (1.2 m wide, 2.6 m high, 7 m long, 10 cm walls) open at its sunny end: its light falling off along it.
## Physical sky and a shadowed sun from the window's side (as GI Lab's); AgX, a fixed exposure; no SSAO, SSIL, SSR or
## SDFGI unless --set turns them on (env.sdfgi_enabled=true ...).

var sun: DirectionalLight3D
var _mats := {}


func build(p_args: Dictionary) -> void:
	args = p_args
	bench_name = "gi_rooms"
	_setup_common()
	var sky := Sky.new()
	var sky_mat := PhysicalSkyMaterial.new()
	sky_mat.turbidity = 8.0
	sky_mat.mie_coefficient = 0.004
	sky.sky_material = sky_mat
	sky.radiance_size = Sky.RADIANCE_SIZE_256
	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	env.tonemap_exposure = float(args.get("gi_exposure", "1.0"))
	env.glow_enabled = false
	env.ssao_enabled = false
	env.ssil_enabled = false
	env.ssr_enabled = false
	env.sdfgi_enabled = false
	sun = DirectionalLight3D.new()
	sun.name = "BenchSun"
	# From +z (the windows' side), 35 degrees up, a little from +x (GI Lab's).
	sun.rotation_degrees = Vector3(-35.0, 20.0, 0.0)
	sun.light_energy = 2.5
	sun.light_color = Color(1.0, 0.95, 0.88)
	sun.shadow_enabled = true
	sun.directional_shadow_mode = DirectionalLight3D.SHADOW_PARALLEL_4_SPLITS
	sun.directional_shadow_max_distance = 60.0
	sun.light_angular_distance = 0.5
	apply_sun_overrides(sun)
	add_child(sun)

	_mat("ground", Color(0.45, 0.45, 0.43))
	_mat("white", Color(0.8, 0.8, 0.78))
	_mat("floor", Color(0.55, 0.5, 0.45))
	_mat("red", Color(0.7, 0.08, 0.06))

	_box("ground", Vector3(-40, -0.2, -40), Vector3(40, 0.0, 40))

	# The two rooms: inside y 0..2.6, z 0..3; the first x 0..2.5, the second x 2.6..5.1 (the partition x 2.5..2.6). The
	# exterior walls and the ceiling slab 15 cm (--room_wall=<m> thickens them outwards, the insides the same: milestone
	# 339's check of what the rooms' thin shell lets through).
	var rw := float(args.get("room_wall", "0.15"))
	_box("floor", Vector3(-rw, 0.0, -rw), Vector3(5.1 + rw, 0.02, 3.0 + rw)) # the floor
	_box("white", Vector3(-rw, 2.6, -rw), Vector3(5.1 + rw, 2.6 + rw, 3.0 + rw)) # the ceiling slab
	_box("white", Vector3(-rw, 0.0, -rw), Vector3(5.1 + rw, 2.6, 0.0)) # the back wall
	_box("red", Vector3(-rw, 0.0, 0.0), Vector3(0.0, 2.6, 3.0)) # the first room's left wall
	_box("white", Vector3(5.1, 0.0, 0.0), Vector3(5.1 + rw, 2.6, 3.0)) # the second room's right wall
	# The partition, with a doorway (z 0.3..1.2, y 0..2.0) at its back.
	_box("white", Vector3(2.5, 0.0, 0.0), Vector3(2.6, 2.6, 0.3))
	_box("white", Vector3(2.5, 2.0, 0.3), Vector3(2.6, 2.6, 1.2))
	_box("white", Vector3(2.5, 0.0, 1.2), Vector3(2.6, 2.6, 3.0))
	# The front wall (z 3..3.15): the first room's window (x 0.6..1.9, y 0.9..2.1); the second room's, none.
	_box("white", Vector3(-rw, 0.0, 3.0), Vector3(0.6, 2.6, 3.0 + rw))
	_box("white", Vector3(0.6, 0.0, 3.0), Vector3(1.9, 0.9, 3.0 + rw))
	_box("white", Vector3(0.6, 2.1, 3.0), Vector3(1.9, 2.6, 3.0 + rw))
	_box("white", Vector3(1.9, 0.0, 3.0), Vector3(5.1 + rw, 2.6, 3.0 + rw))

	# The closet: inside x 8.05..9.55, y 0..2.2, z 0.05..1.55; boards 5 cm.
	_box("white", Vector3(8.0, 2.2, 0.0), Vector3(9.6, 2.25, 1.6)) # roof
	_box("white", Vector3(8.0, 0.0, 0.0), Vector3(9.6, 2.2, 0.05))
	_box("white", Vector3(8.0, 0.0, 1.55), Vector3(9.6, 2.2, 1.6))
	_box("white", Vector3(8.0, 0.0, 0.05), Vector3(8.05, 2.2, 1.55))
	_box("white", Vector3(9.55, 0.0, 0.05), Vector3(9.6, 2.2, 1.55))

	# The corridor: inside x -6.0..-4.8, y 0..2.6, z -4..3, open at z 3 (the sun's side), closed at z -4. Its walls and
	# roof 10 cm (--corridor_wall=<m> thickens them outwards, the inside the same: milestone 331's check of what a thin
	# wall lets through).
	var cw := float(args.get("corridor_wall", "0.1"))
	_box("floor", Vector3(-6.0 - cw, 0.0, -4.0 - cw), Vector3(-4.8 + cw, 0.02, 3.0))
	_box("white", Vector3(-6.0 - cw, 2.6, -4.0 - cw), Vector3(-4.8 + cw, 2.6 + cw, 3.0))
	_box("white", Vector3(-6.0 - cw, 0.0, -4.0 - cw), Vector3(-6.0, 2.6, 3.0))
	_box("white", Vector3(-4.8, 0.0, -4.0 - cw), Vector3(-4.8 + cw, 2.6, 3.0))
	_box("white", Vector3(-6.0, 0.0, -4.0 - cw), Vector3(-4.8, 2.6, -4.0))

	fixed_cameras = {
		"rooms_lit": {"pos": Vector3(2.25, 1.6, 2.75), "target": Vector3(0.3, 0.8, 0.3), "fov": 75.0, "time": 0.0,
			"purpose": "the lit small room from its window corner: the sun's patch, the red wall, the ceiling lit by the floor"},
		"rooms_dark": {"pos": Vector3(4.85, 1.5, 2.8), "target": Vector3(2.6, 1.0, 0.7), "fov": 75.0, "time": 0.0,
			"purpose": "the windowless room towards the doorway: light round the door's edge, none through the 10 cm partition"},
		"rooms_closet": {"pos": Vector3(8.8, 1.2, 0.2), "target": Vector3(8.8, 1.1, 1.5), "fov": 80.0, "time": 0.0,
			"purpose": "inside the sealed closet of 5 cm boards, facing its sunlit side: any light is a leak"},
		"rooms_corridor": {"pos": Vector3(-5.4, 1.6, -3.8), "target": Vector3(-5.4, 1.1, 3.0), "fov": 70.0, "time": 0.0,
			"purpose": "down the corridor from its closed end towards its sunny opening: the light falling off along it"},
	}
	flythrough = CameraPath.from_array([
		[0.0, Vector3(2.25, 1.6, 2.75), Vector3(0.3, 0.8, 0.3), 75.0],
		[8.0, Vector3(4.85, 1.5, 2.8), Vector3(2.6, 1.0, 0.7), 75.0],
		[16.0, Vector3(-5.4, 1.6, -3.8), Vector3(-5.4, 1.1, 3.0), 70.0],
		[24.0, Vector3(2.25, 1.6, 2.75), Vector3(0.3, 0.8, 0.3), 75.0],
	])
	info = {"sun": {"elevation_deg": 35.0, "azimuth_deg": 20.0, "energy": sun.light_energy}}


func _mat(p_name: String, p_color: Color) -> void:
	var m := StandardMaterial3D.new()
	m.albedo_color = p_color
	m.roughness = 0.9
	_mats[p_name] = m


func _box(p_mat: String, p_from: Vector3, p_to: Vector3) -> void:
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = p_to - p_from
	mi.mesh = bm
	mi.material_override = _mats[p_mat]
	mi.position = (p_from + p_to) * 0.5
	add_child(mi)

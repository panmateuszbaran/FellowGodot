extends Node3D
## FellowEngine's image regression suite: plants in the wind whose material has five textures (milestone 390, decision
## 0547) — albedo, metallic, roughness, normal and ambient occlusion, as many units as a StandardMaterial3D with a
## normal map and AO takes. On the Compatibility renderer with a web browser's or a phone's 16 texture units the wind's
## samplers once shared units with the fourth and fifth (stock's -12 and -13 counted down from the fragment stage's
## limit): the gust field was read from the AO texture and the plants barely bent.


func _checker(p_a: Color, p_b: Color) -> ImageTexture:
	var img := Image.create(64, 64, false, Image.FORMAT_RGBA8)
	for y in 64:
		for x in 64:
			img.set_pixel(x, y, p_a if (x / 8 + y / 8) % 2 == 0 else p_b)
	img.generate_mipmaps()
	return ImageTexture.create_from_image(img)


func _mat() -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = Color(0.3, 0.6, 0.25)
	m.albedo_texture = _checker(Color(1, 1, 1), Color(0.7, 0.8, 0.6))
	m.metallic_texture = _checker(Color(0, 0, 0), Color(0.1, 0.1, 0.1))
	m.roughness_texture = _checker(Color(1, 1, 1), Color(0.8, 0.8, 0.8))
	m.roughness = 0.9
	m.normal_enabled = true
	m.normal_texture = _checker(Color(0.5, 0.5, 1.0), Color(0.6, 0.5, 0.9))
	m.ao_enabled = true
	m.ao_texture = _checker(Color(1, 1, 1), Color(0.5, 0.5, 0.5))
	m.set("wind", true)
	m.set("wind_height", 3.0)
	m.set("wind_bend", 0.6)
	return m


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

	var mat := _mat()
	for i in 7:
		var stalk := MeshInstance3D.new()
		var cm := CylinderMesh.new()
		cm.top_radius = 0.05
		cm.bottom_radius = 0.3
		cm.height = 3.0
		cm.material = mat
		stalk.mesh = _lifted(cm, 1.5)
		stalk.position = Vector3(i - 3.0, 0, -1.0 - (i % 2))
		add_child(stalk)

	var wind := FellowWind3D.new()
	wind.speed = 8.0
	wind.gustiness = 1.0
	wind.rotation_degrees = Vector3(0, 90, 0)
	add_child(wind)

extends Node3D
## FellowEngine's image regression suite: a flat FellowTerrain3D with one textured layer beside a StandardMaterial3D plane
## of the same colour and texture (milestone 396, decision 0553), lit without shadows: the terrain's albedo drawn alike
## on every renderer (on Compatibility it had been darker: its shader works in linear light, and that renderer takes
## ALBEDO as sRGB).

func _checker() -> ImageTexture:
	var img := Image.create(64, 64, true, Image.FORMAT_RGBA8)
	for y in 64:
		for x in 64:
			img.set_pixel(x, y, Color(0.9, 0.9, 0.9) if (x / 8 + y / 8) % 2 == 0 else Color(0.5, 0.5, 0.5))
	img.generate_mipmaps()
	return ImageTexture.create_from_image(img)

func _ready() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.3, 0.3, 0.35)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.3, 0.3, 0.3)
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-60, 30, 0)
	add_child(sun)
	var c := Color(0.55, 0.45, 0.35)
	var tex := _checker()
	var t = ClassDB.instantiate("FellowTerrain3D")
	var img := Image.create(33, 33, false, Image.FORMAT_RF)
	t.heightmap = img
	t.vertex_spacing = 0.5
	var l = ClassDB.instantiate("FellowTerrainLayer")
	l.albedo_color = c
	l.albedo_texture = tex
	l.texture_size = 1.0
	t.layers = [l]
	t.macro_variation = 0.0
	t.position = Vector3(-8, 0, 0)
	add_child(t)
	var m := MeshInstance3D.new()
	var p := PlaneMesh.new()
	p.size = Vector2(8, 16)
	var mat := StandardMaterial3D.new()
	mat.albedo_color = c
	mat.albedo_texture = tex
	mat.uv1_triplanar = true
	mat.uv1_world_triplanar = true
	mat.roughness = 1.0
	mat.metallic_specular = 0.5
	p.material = mat
	m.mesh = p
	m.position = Vector3(4, 0.01, 0)
	add_child(m)

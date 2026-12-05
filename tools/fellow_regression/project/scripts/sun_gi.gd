extends Node3D
## FellowEngine's image regression suite: a sun's light function in the global illumination (milestone 324, decision
## 0476; rendering/fellow/lights/projectors_in_gi, on) — a court of white walls and a red one, open above, lit through
## SDFGI by a sun from the left with a light function of broad stripes (a pergola's shade, 2 m a stripe): the floor's
## stripes of sunlight and shade, and the bounce light on the shaded walls theirs (the light the stripes let through).


func _box(p_mat: Material, p_pos: Vector3, p_size: Vector3) -> void:
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = p_size
	mi.mesh = bm
	mi.material_override = p_mat
	add_child(mi)
	mi.position = p_pos


func _ready() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0, 0, 0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_DISABLED
	env.sdfgi_enabled = true
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)

	var white := StandardMaterial3D.new()
	white.albedo_color = Color(0.8, 0.8, 0.78)
	white.roughness = 1.0
	var red := StandardMaterial3D.new()
	red.albedo_color = Color(0.7, 0.15, 0.1)
	red.roughness = 1.0
	_box(white, Vector3(0, -0.1, 0), Vector3(6.4, 0.2, 6.4))
	_box(white, Vector3(-3.1, 1.5, 0), Vector3(0.2, 3.0, 6.4))
	_box(red, Vector3(3.1, 1.5, 0), Vector3(0.2, 3.0, 6.4))
	_box(white, Vector3(0, 1.5, -3.1), Vector3(6.4, 3.0, 0.2))

	var sun := DirectionalLight3D.new()
	sun.light_energy = 2.0
	sun.shadow_enabled = true
	add_child(sun)
	sun.rotation = Vector3(deg_to_rad(-55.0), deg_to_rad(-80.0), 0.0) # (from the left: the red wall in the sun)

	# Stripes across the light's plane: full light and a tenth, 2 m each (the texture repeats every 4 m).
	var img := Image.create(32, 32, true, Image.FORMAT_RGBA8)
	for y in 32:
		for x in 32:
			img.set_pixel(x, y, Color(1, 1, 1) if x < 16 else Color(0.35, 0.35, 0.35))
	img.generate_mipmaps()
	var lf := FellowLightFunction3D.new()
	lf.texture = ImageTexture.create_from_image(img)
	lf.size = Vector2(4.0, 4.0)
	lf.strength = 1.0
	sun.add_child(lf)

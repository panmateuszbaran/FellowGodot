extends Node3D
## FellowEngine's image regression suite: decals (milestone 403, decision 0560; the Compatibility renderer's with
## rendering/fellow/shading/compatibility_decals, stock elsewhere) — on a lit stone floor, a wall and a box: a round
## decal with an albedo and a normal map of rings (its upper fade over the box's side), a square on the wall with an ORM
## texture (a metallic, smooth band), a glowing emission-only mark, two overlapping decals ordered by a sorting offset
## (the second modulated and faded by the angle to its normal), and a decal whose cull mask leaves out a second box's
## layer.
## The textures are made here, in code.


func _box(p_mat: Material, p_pos: Vector3, p_size: Vector3, p_layers: int = 1) -> void:
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = p_size
	mi.mesh = bm
	mi.material_override = p_mat
	mi.position = p_pos
	mi.layers = p_layers
	add_child(mi)


func _image(p_size: int, p_texel: Callable) -> ImageTexture:
	var img := Image.create_empty(p_size, p_size, false, Image.FORMAT_RGBA8)
	for y in p_size:
		for x in p_size:
			var u := (x + 0.5) / p_size * 2.0 - 1.0
			var v := (y + 0.5) / p_size * 2.0 - 1.0
			img.set_pixel(x, y, p_texel.call(u, v))
	img.generate_mipmaps()
	return ImageTexture.create_from_image(img)


func _decal(p_pos: Vector3, p_rot: Vector3, p_size: Vector3) -> Decal:
	var d := Decal.new()
	d.position = p_pos
	d.rotation = p_rot
	d.size = p_size
	add_child(d)
	return d


func _ready() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.3, 0.38, 0.5)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.3, 0.32, 0.36)
	env.ambient_light_energy = 0.5
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)

	var stone := StandardMaterial3D.new()
	stone.albedo_color = Color(0.6, 0.58, 0.55)
	stone.roughness = 0.9
	_box(stone, Vector3(0, -0.05, 0), Vector3(12, 0.1, 10))
	_box(stone, Vector3(0, 1.5, -2.55), Vector3(12, 3, 0.1))
	_box(stone, Vector3(-1.2, 0.3, 0.2), Vector3(0.7, 0.6, 0.7))
	_box(stone, Vector3(-3.0, 0.3, 1.2), Vector3(0.6, 0.6, 0.6), 2)

	var sun := DirectionalLight3D.new()
	sun.rotation = Vector3(deg_to_rad(-50.0), deg_to_rad(30.0), 0)
	sun.light_energy = 1.4
	sun.shadow_enabled = true
	add_child(sun)

	# A round decal of coloured rings, with their normals (its upper fade over the box's side).
	var rings_albedo := _image(128, func(u: float, v: float) -> Color:
		var r := sqrt(u * u + v * v)
		var a := clampf((1.0 - r) * 8.0, 0.0, 1.0)
		var band := int(r * 6.0) % 2
		return Color(0.85, 0.3, 0.15, a) if band == 0 else Color(0.95, 0.85, 0.3, a))
	var rings_normal := _image(128, func(u: float, v: float) -> Color:
		var r := maxf(sqrt(u * u + v * v), 0.001)
		var s := sin(r * 6.0 * PI) * 0.6
		var nx := u / r * s
		var ny := v / r * s
		return Color(nx * 0.5 + 0.5, -ny * 0.5 + 0.5, 1.0, 1.0))
	var d1 := _decal(Vector3(-1.0, 0.0, 0.4), Vector3.ZERO, Vector3(2.2, 1.2, 2.2))
	d1.texture_albedo = rings_albedo
	d1.texture_normal = rings_normal
	d1.upper_fade = 0.6
	d1.lower_fade = 0.2

	# A square on the wall with an ORM band: metallic and smooth across its middle.
	var square_albedo := _image(64, func(u: float, v: float) -> Color:
		return Color(0.2, 0.45, 0.8, 1.0) if absf(u) < 0.9 and absf(v) < 0.9 else Color(0.9, 0.9, 0.9, 1.0))
	var band_orm := _image(64, func(u: float, v: float) -> Color:
		var metal := 1.0 if absf(v) < 0.3 else 0.0
		return Color(1.0, 0.15 if metal > 0.5 else 0.8, metal, 1.0))
	var d2 := _decal(Vector3(1.4, 1.5, -2.5), Vector3(PI / 2.0, 0, 0), Vector3(1.6, 0.4, 1.2))
	d2.texture_albedo = square_albedo
	d2.texture_orm = band_orm

	# A glowing mark, emission only.
	var glow := _image(64, func(u: float, v: float) -> Color:
		var on := absf(u) < 0.15 or absf(v) < 0.15
		var r := sqrt(u * u + v * v)
		return Color(0.2, 1.0, 0.6, 1.0) if on and r < 0.85 else Color(0, 0, 0, 1.0))
	var d3 := _decal(Vector3(2.2, 0.0, 1.0), Vector3(0, 0.4, 0), Vector3(1.2, 0.6, 1.2))
	d3.texture_emission = glow
	d3.emission_energy = 2.0

	# Two overlapping decals: the second (a higher sorting offset) modulated, faded by the angle to its normal.
	var spot := _image(64, func(u: float, v: float) -> Color:
		var r := sqrt(u * u + v * v)
		return Color(1, 1, 1, clampf((1.0 - r) * 4.0, 0.0, 1.0)))
	var d4 := _decal(Vector3(0.6, 0.0, 1.6), Vector3.ZERO, Vector3(1.4, 0.8, 1.4))
	d4.texture_albedo = spot
	d4.modulate = Color(0.2, 0.3, 0.9)
	var d5 := _decal(Vector3(1.1, 0.0, 1.9), Vector3(0, 0.0, 0.3), Vector3(1.4, 0.8, 1.4))
	d5.texture_albedo = spot
	d5.modulate = Color(0.9, 0.2, 0.6, 0.85)
	d5.sorting_offset = 1.0
	d5.normal_fade = 0.5

	# A decal over the box whose cull mask leaves the box's layer (2) out: the floor only.
	var d6 := _decal(Vector3(-3.0, 0.0, 1.2), Vector3.ZERO, Vector3(1.2, 1.6, 1.2))
	d6.texture_albedo = square_albedo
	d6.cull_mask = 1

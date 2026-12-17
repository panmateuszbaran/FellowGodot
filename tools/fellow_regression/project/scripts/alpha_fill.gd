extends Node3D
## FellowEngine's image regression suite (milestone 452, decision 0610): glTF's fix_alpha_border. A hair card (light
## strands on a texture black where it is transparent, as most exporters write it; built here: no file), written to a
## glTF file in memory and read back twice: above as stock Godot reads it, below with
## GLTFState.fix_alpha_border, which fills the colour under the transparent texels from the strands around them. Both with
## mipmaps, as the importer makes them, blended by their alpha against a pale sky at four sizes: the stock cards' strands
## darken and grey as their mipmaps average the black in, the filled ones keep their colour.

const SIZE := 128
const STRAND := Color(0.95, 0.86, 0.66)


func _card_texture() -> ImageTexture:
	var img := Image.create_empty(SIZE, SIZE, false, Image.FORMAT_RGBA8)
	for y in SIZE:
		for x in SIZE:
			# Eight strands down the card, a little wave, soft edges two texels wide; black where nothing is.
			var u := fposmod(x + 3.0 * sin(y * 0.07), 16.0) - 8.0
			var a := clampf((5.0 - absf(u)) * 0.5, 0.0, 1.0)
			var shade := 0.8 + 0.2 * sin(y * 0.3 + x)
			img.set_pixel(x, y, Color(STRAND.r * shade, STRAND.g * shade, STRAND.b * shade, a) if a > 0.0 else Color(0, 0, 0, 0))
	return ImageTexture.create_from_image(img)


func _glb() -> PackedByteArray:
	var root := Node3D.new()
	var card := MeshInstance3D.new()
	card.name = "Card"
	var quad := QuadMesh.new()
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.albedo_texture = _card_texture()
	quad.material = mat
	card.mesh = quad
	root.add_child(card)
	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	doc.append_from_scene(root, state)
	var bytes := doc.generate_buffer(state)
	root.free()
	return bytes


func _read(p_bytes: PackedByteArray, p_fix: bool) -> Node3D:
	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	state.fix_alpha_border = p_fix
	doc.append_from_buffer(p_bytes, "", state)
	var scene := doc.generate_scene(state) as Node3D
	for mi in scene.find_children("*", "MeshInstance3D", true, false):
		var mesh := (mi as MeshInstance3D).mesh
		for i in mesh.get_surface_count():
			var m := mesh.surface_get_material(i) as BaseMaterial3D
			# Mipmaps as the importer makes them (a glTF read at run time keeps its images without).
			var img := m.albedo_texture.get_image()
			img.generate_mipmaps()
			m.albedo_texture = ImageTexture.create_from_image(img)
			m.texture_filter = BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	return scene


func _ready() -> void:
	var env := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_COLOR
	e.background_color = Color(0.72, 0.78, 0.86)
	env.environment = e
	add_child(env)
	var bytes := _glb()
	# Above as stock reads it, below with the fill; from the left 110, 33, 16 and 8 pixels high (the 128 texels at their
	# first, third, fourth and fifth level).
	var sizes := [0.4, 0.12, 0.06, 0.03]
	var columns := [-0.62, -0.18, 0.18, 0.45]
	for fix in [false, true]:
		for c in sizes.size():
			var card := _read(bytes, fix)
			add_child(card)
			card.scale = Vector3.ONE * sizes[c] * 2.0
			card.position = Vector3(columns[c] * 2.0, (-0.24 if fix else 0.24) * 2.0, -2.0)
	var cam := Camera3D.new()
	cam.name = "Camera"
	cam.fov = 60.0
	add_child(cam)
	cam.current = true

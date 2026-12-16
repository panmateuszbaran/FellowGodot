extends Node3D
## FellowEngine's image regression suite (milestone 448, decision 0606): skin's subsurface scattering at two distances.
## Two head-sized spheres (skin mode, strength 1) with fine stripes 4 mm apart, at 0.6 and 2.5 m, lit from the side.
## Stock blurs by a share of the screen: the stripes soften, the far sphere's most, and the terminator reddens across
## centimetres. With rendering/fellow/shading/sss_real_size the blur is skin's own millimetres at both.

func _ready() -> void:
	var we := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_COLOR
	e.background_color = Color(0.35, 0.38, 0.42)
	e.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	e.ambient_light_color = Color(0.25, 0.27, 0.3)
	e.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	we.environment = e
	add_child(we)
	var sun := DirectionalLight3D.new()
	sun.shadow_enabled = true
	sun.rotation_degrees = Vector3(-30.7, 70, 0) # (from the upper right, a little in front)
	add_child(sun)
	# Stripes: skin with darker lines 1 texel wide every 8 texels (on a 0.1 m sphere's 0.63 m equator, 4 mm apart).
	var img := Image.create_empty(1024, 512, false, Image.FORMAT_RGBA8)
	img.fill(Color(0.85, 0.62, 0.52))
	for x in range(0, 1024, 8):
		img.fill_rect(Rect2i(x, 0, 1, 512), Color(0.45, 0.3, 0.25))
	img.generate_mipmaps()
	var tex := ImageTexture.create_from_image(img)
	var m := StandardMaterial3D.new()
	m.albedo_texture = tex
	m.roughness = 0.6
	m.subsurf_scatter_enabled = true
	m.subsurf_scatter_skin_mode = true
	m.subsurf_scatter_strength = 1.0
	var sm := SphereMesh.new()
	sm.radius = 0.1
	sm.height = 0.2
	sm.radial_segments = 96
	sm.rings = 48
	for spec: Array in [[Vector3(-0.07, 0.0, -0.6)], [Vector3(0.75, 0.0, -2.5)]]:
		var mi := MeshInstance3D.new()
		mi.mesh = sm
		mi.material_override = m
		mi.position = spec[0]
		add_child(mi)
	var cam := Camera3D.new()
	cam.fov = 30.0
	add_child(cam)
	cam.current = true

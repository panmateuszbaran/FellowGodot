extends Node3D
## FellowEngine's image regression suite (milestone 449, decision 0607): hair lit as its fibres reflect light. Three
## heads of hair (spheres, their fibres along the meridians: the sphere's binormal), black, brown and blond, with a
## texture of painted strands (built here from a fixed seed: no file); above as GGX's anisotropic lobe (the showcase's
## hair until milestone 449), below with BaseMaterial3D.hair (Marschner's R, TT and TRT). A sun from the front left and a
## light behind the heads, whose light comes through the hair at their rims (TT).

const SIZE := 256
const COLOURS := [Color(0.03, 0.025, 0.02), Color(0.3, 0.17, 0.08), Color(0.75, 0.6, 0.4)]


func _strands() -> ImageTexture:
	var img := Image.create_empty(SIZE, SIZE, false, Image.FORMAT_RGBA8)
	var rng := RandomNumberGenerator.new()
	rng.seed = 449
	var column := PackedFloat32Array()
	for x in SIZE:
		column.append(rng.randf_range(0.55, 1.25))
	for y in SIZE:
		for x in SIZE:
			# Strands two to three texels wide: each column its brightness, a little wave down the texture.
			var xs := posmod(x + int(2.0 * sin(y * 0.05 + x * 0.3)), SIZE)
			var v := 0.5 * (column[xs] + column[posmod(xs + 1, SIZE)])
			img.set_pixel(x, y, Color(v * 0.8, v * 0.8, v * 0.8, 1.0).linear_to_srgb())
	img.generate_mipmaps()
	return ImageTexture.create_from_image(img)


func _ready() -> void:
	var env := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_SKY
	e.sky = Sky.new()
	e.sky.sky_material = ProceduralSkyMaterial.new()
	e.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	env.environment = e
	add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-35, -40, 0)
	sun.light_angular_distance = 1.0
	sun.shadow_enabled = true
	add_child(sun)
	var back := OmniLight3D.new()
	back.position = Vector3(0, 1.4, -1.6)
	back.omni_range = 6.0
	back.light_energy = 3.0
	add_child(back)
	var cam := Camera3D.new()
	cam.name = "Camera"
	cam.fov = 40.0
	add_child(cam)
	cam.position = Vector3(0, 1.05, 3.4)
	cam.look_at(Vector3(0, 0.95, 0), Vector3.UP)
	cam.current = true
	var tex := _strands()
	var sphere := SphereMesh.new()
	sphere.radius = 0.35
	sphere.height = 0.7
	sphere.radial_segments = 96
	sphere.rings = 48
	for row in 2:
		for i in COLOURS.size():
			var m := StandardMaterial3D.new()
			m.albedo_texture = tex
			m.albedo_color = COLOURS[i]
			m.roughness = 0.55 if row == 0 else 0.3
			m.metallic_specular = 0.3
			m.anisotropy_enabled = true
			m.anisotropy = 0.85
			m.hair = row == 1
			var mi := MeshInstance3D.new()
			mi.mesh = sphere
			mi.material_override = m
			mi.position = Vector3((i - 1) * 0.85, 1.4 - row * 0.85, 0)
			add_child(mi)

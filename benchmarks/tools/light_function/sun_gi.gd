extends SceneTree
# FellowEngine's light function lab (milestone 324, decision 0476): a sun's light function in SDFGI's bounces.
#   godot --path benchmarks/tools/light_function -s sun_gi.gd --resolution 640x360 --fixed-fps 60 -- --phase=none|off|on
#         --out=<png> [--pattern=1] [--frames=150]
# A room of a floor and three walls 2 m high, open above, under a sun from the side (the floor and one wall in its
# light, two walls in shade: lit by the bounces alone), SDFGI, no ambient light, no sky. --phase=none: no light
# function; off: a uniform function of half the light (188 in 8-bit sRGB: 0.503 linear) with
# rendering/fellow/lights/projectors_in_gi off (the surfaces halved, the bounces not); on: with it on (the bounces halved
# too: every pixel 0.503 of the one without).
# Compare with benchmarks/tools/ies/ies_gi_compare.py <none.png> <off.png> <on.png>.
# --pattern=1: a checker of full and a fifth of the light, 2 m a square, instead (a picture: the walls' bounce lit in
# squares with the setting on).
var _n := 150
var _frames := 0
var _out := "/tmp/sun_gi.png"
var _phase := "none"
var _pattern := false


func _box(p_mat: Material, p_pos: Vector3, p_size: Vector3) -> void:
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = p_size
	mi.mesh = bm
	mi.material_override = p_mat
	mi.position = p_pos
	mi.gi_mode = GeometryInstance3D.GI_MODE_STATIC
	get_root().add_child(mi)


func _init() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			_out = a.substr(6)
		elif a.begins_with("--frames="):
			_n = int(a.substr(9))
		elif a.begins_with("--phase="):
			_phase = a.substr(8)
		elif a == "--pattern=1":
			_pattern = true
	ProjectSettings.set_setting("rendering/fellow/lights/projectors_in_gi", _phase == "on")

	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0, 0, 0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_DISABLED
	env.reflected_light_source = Environment.REFLECTION_SOURCE_DISABLED
	env.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	env.sdfgi_enabled = true
	env.sdfgi_use_occlusion = true
	var we := WorldEnvironment.new()
	we.environment = env
	get_root().add_child(we)

	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.8, 0.8, 0.8)
	mat.roughness = 1.0
	mat.metallic_specular = 0.0
	_box(mat, Vector3(0, -0.1, 0), Vector3(6.4, 0.2, 6.4))
	_box(mat, Vector3(-3.1, 1.0, 0), Vector3(0.2, 2.0, 6.4))
	_box(mat, Vector3(3.1, 1.0, 0), Vector3(0.2, 2.0, 6.4))
	_box(mat, Vector3(0, 1.0, -3.1), Vector3(6.4, 2.0, 0.2))

	var cam := Camera3D.new()
	get_root().add_child(cam)
	cam.look_at_from_position(Vector3(0, 4.6, 4.6), Vector3(0, 0.6, -0.6))

	var sun := DirectionalLight3D.new()
	sun.light_energy = 1.5
	sun.light_specular = 0.0
	sun.shadow_enabled = true
	get_root().add_child(sun)
	# (from the left, 50 degrees up: the floor and the right wall's inner face lit, the left wall's and the back wall's
	# inner faces in shade)
	sun.rotation = Vector3(deg_to_rad(-50.0), deg_to_rad(-90.0), 0.0)

	if _phase != "none":
		var img: Image
		if _pattern:
			img = Image.create(64, 64, true, Image.FORMAT_RGBA8)
			for y in 64:
				for x in 64:
					var on := ((x / 32) + (y / 32)) % 2 == 0
					img.set_pixel(x, y, Color(1, 1, 1) if on else Color(0.2, 0.2, 0.2).linear_to_srgb())
		else:
			img = Image.create(16, 16, true, Image.FORMAT_RGBA8)
			img.fill(Color(188.0 / 255.0, 188.0 / 255.0, 188.0 / 255.0)) # (0.503 linear; set_pixel() truncates 187.5)
		img.generate_mipmaps()
		var lf := FellowLightFunction3D.new()
		lf.texture = ImageTexture.create_from_image(img)
		lf.size = Vector2(4.0, 4.0)
		lf.strength = 1.0
		sun.add_child(lf)


func _process(_d: float) -> bool:
	_frames += 1
	if _frames == _n:
		get_root().get_texture().get_image().save_png(_out)
		return true
	return false

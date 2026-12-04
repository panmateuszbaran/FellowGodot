extends SceneTree
# FellowEngine's light function lab (milestone 322, decision 0474): a sun's light function in the volumetric fog.
#   godot --path benchmarks/tools/light_function -s sun_fog.gd --resolution 640x360 --fixed-fps 60 -- --out=<prefix>
#         [--uniform=1]
# Default: a sun low over a floor in fog with a canopy's light function (a seamless cellular noise, 6 m a tile), seen
# across the light: rendering/fellow/lights/projectors_in_fog off, then on (<prefix>_off.png, <prefix>_on.png) — the
# fog's light through the canopy in shafts with the setting on. --uniform=1, the check: no surfaces, no ambient light,
# a uniform light function of half the light (0.5 linear: 188 in 8-bit sRGB, 0.503): with the setting on the fog is that
# share of the fog with it off everywhere — the ratio printed.
var _frames := 0
var _out := "/tmp/sun_fog"
var _uniform := false
var _off: Image


func _init() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			_out = a.substr(6)
		elif a == "--uniform=1":
			_uniform = true
	ProjectSettings.set_setting("rendering/fellow/lights/projectors_in_fog", false)
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0, 0, 0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR if not _uniform else Environment.AMBIENT_SOURCE_DISABLED
	env.ambient_light_color = Color(0.05, 0.06, 0.08)
	env.volumetric_fog_enabled = true
	env.volumetric_fog_density = 0.04
	env.volumetric_fog_length = 40.0
	env.volumetric_fog_ambient_inject = 0.0
	env.tonemap_mode = Environment.TONE_MAPPER_LINEAR if _uniform else Environment.TONE_MAPPER_AGX
	var we := WorldEnvironment.new()
	we.environment = env
	get_root().add_child(we)
	var cam := Camera3D.new()
	get_root().add_child(cam)
	cam.look_at_from_position(Vector3(0, 2.0, 10.0), Vector3(0, 2.5, 0))

	var tex: Texture2D
	if _uniform:
		var img := Image.create_empty(4, 4, false, Image.FORMAT_RGBA8)
		img.fill(Color(188.0 / 255.0, 188.0 / 255.0, 188.0 / 255.0))
		tex = ImageTexture.create_from_image(img)
	else:
		var mat := StandardMaterial3D.new()
		mat.albedo_color = Color(0.5, 0.45, 0.35)
		var floor_mesh := MeshInstance3D.new()
		var pm := PlaneMesh.new()
		pm.size = Vector2(60, 60)
		floor_mesh.mesh = pm
		floor_mesh.material_override = mat
		get_root().add_child(floor_mesh)
		var noise := FastNoiseLite.new()
		noise.noise_type = FastNoiseLite.TYPE_CELLULAR
		noise.frequency = 0.03
		noise.seed = 3
		var nt := NoiseTexture2D.new()
		nt.noise = noise
		nt.seamless = true
		nt.width = 256
		nt.height = 256
		var ramp := Gradient.new() # (gaps of light in a darker canopy)
		ramp.set_color(0, Color(0.05, 0.05, 0.05))
		ramp.set_color(1, Color(1, 1, 1))
		ramp.set_offset(0, 0.45)
		ramp.set_offset(1, 0.75)
		nt.color_ramp = ramp
		tex = nt

	var sun := DirectionalLight3D.new()
	sun.rotation = Vector3(deg_to_rad(-40.0), deg_to_rad(15.0), 0)
	sun.light_energy = 2.0
	sun.shadow_enabled = not _uniform
	get_root().add_child(sun)
	var lf := FellowLightFunction3D.new()
	lf.texture = tex
	lf.size = Vector2(6, 6)
	sun.add_child(lf)


func _linear(c: float) -> float:
	return c / 12.92 if c <= 0.04045 else pow((c + 0.055) / 1.055, 2.4)


func _process(_d: float) -> bool:
	_frames += 1
	if _frames == 90:
		_off = get_root().get_texture().get_image()
		_off.save_png(_out + "_off.png")
		ProjectSettings.set_setting("rendering/fellow/lights/projectors_in_fog", true)
	elif _frames == 180:
		var on := get_root().get_texture().get_image()
		on.save_png(_out + "_on.png")
		if _uniform:
			var sa := 0.0
			var sb := 0.0
			var worst := 0.0
			var n := 0
			for y in range(0, on.get_height(), 3):
				for x in range(0, on.get_width(), 3):
					var a := _linear(_off.get_pixel(x, y).r)
					if a < 0.02:
						continue
					var b := _linear(on.get_pixel(x, y).r)
					sa += a
					sb += b
					worst = max(worst, abs(b / a - 0.503))
					n += 1
			print("UNIFORM pixels=%d ratio=%.4f (0.503 expected) worst=%.4f" % [n, sb / max(sa, 1e-6), worst])
		return true
	return false

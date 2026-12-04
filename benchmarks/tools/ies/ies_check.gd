extends SceneTree
# FellowEngine's IES profile lab (milestone 315, decision 0467): a light 2 m over a white floor seen straight down from
# above (orthographic), drawn without and then with a FellowIESTexture of a profile as its projector. The floor's
# picture with the profile over the one without is the share of the light's peak intensity the profile gives each
# direction: compared, pixel by pixel, with FellowIESProfile.get_candela_at() for the direction from the light to the
# floor (nadir down, the plane C0 through +X, C90 through -Z), and the errors printed.
#   godot --path benchmarks/tools/ies -s ies_check.gd --resolution 512x512 -- --profile=profiles/asym_full.ies
#         [--light=omni|spot] [--spot_angle=60] [--shadow=1: the light's shadow on (stock's projector path)]
#         [--res=256: the texture's resolution] [--frames=20] [--out=<prefix>: <prefix>_without.png, _with.png, _error.png
#         (128 grey: no error; 10 levels a 1 % error)]
#         [--dump=1: the profile's values on a grid of angles printed ("DUMP vertical horizontal candela"), for
#         make_profiles.py --check; no rendering]
const HEIGHT := 2.0
const VIEW := 7.2 # (the floor seen: 7.2 m across)

var _n := 20
var _frames := 0
var _out := ""
var _light: Light3D
var _tex: FellowIESTexture
var _profile: FellowIESProfile
var _gmax := 60.0
var _without: Image


func _init() -> void:
	var path := "profiles/downlight.ies"
	var kind := "omni"
	var spot_angle := 60.0
	var shadow := false
	var res := 256
	var dump := false
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--profile="):
			path = a.substr(10)
		elif a.begins_with("--light="):
			kind = a.substr(8)
		elif a.begins_with("--spot_angle="):
			spot_angle = float(a.substr(13))
		elif a.begins_with("--shadow="):
			shadow = a.substr(9) == "1"
		elif a.begins_with("--res="):
			res = int(a.substr(6))
		elif a.begins_with("--frames="):
			_n = int(a.substr(9))
		elif a.begins_with("--out="):
			_out = a.substr(6)
		elif a == "--dump=1":
			dump = true
	_profile = FellowIESProfile.new()
	var err := _profile.parse(FileAccess.get_file_as_string(path))
	if err != OK:
		push_error("cannot parse " + path)
		quit(1)
		return
	print("PROFILE %s max_candela=%.2f total_lumens=%.1f rated_lumens=%.1f planes=%d angles=%d keywords=%s" % [path, _profile.get_max_candela(), _profile.get_total_lumens(), _profile.rated_lumens, _profile.horizontal_angles.size(), _profile.vertical_angles.size(), str(_profile.keywords)])
	var loaded := ResourceLoader.load(path)
	print("LOADER ", loaded.get_class() if loaded else "null", " same_max=", loaded != null and is_equal_approx((loaded as FellowIESProfile).get_max_candela(), _profile.get_max_candela()))
	if dump:
		for gi in 73:
			for ci in 25:
				print("DUMP %.2f %.2f %.4f" % [gi * 2.5, ci * 15.0, _profile.get_candela_at(gi * 2.5, ci * 15.0)])
		quit(0)
		return

	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0, 0, 0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_DISABLED
	env.reflected_light_source = Environment.REFLECTION_SOURCE_DISABLED
	env.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	var we := WorldEnvironment.new()
	we.environment = env
	get_root().add_child(we)

	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.8, 0.8, 0.8)
	mat.roughness = 1.0
	mat.metallic_specular = 0.0
	var floor_mesh := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(20, 20)
	floor_mesh.mesh = pm
	floor_mesh.material_override = mat
	get_root().add_child(floor_mesh)

	var cam := Camera3D.new()
	cam.projection = Camera3D.PROJECTION_ORTHOGONAL
	cam.size = VIEW
	cam.near = 0.1
	cam.far = 20.0
	get_root().add_child(cam)
	cam.look_at_from_position(Vector3(0, 10, 0), Vector3.ZERO, Vector3(0, 0, -1)) # (screen right +X, screen up -Z)

	_tex = FellowIESTexture.new()
	_tex.profile = _profile
	_tex.resolution = res
	if kind == "spot":
		var sl := SpotLight3D.new()
		sl.spot_range = 30.0
		sl.spot_angle = spot_angle
		sl.spot_attenuation = 0.0
		_light = sl
		_tex.mode = FellowIESTexture.MODE_SPOT
		_tex.spot_angle = spot_angle
		_gmax = min(60.0, spot_angle - 3.0)
	else:
		var ol := OmniLight3D.new()
		ol.omni_range = 30.0
		_light = ol
	_light.light_specular = 0.0
	_light.shadow_enabled = shadow
	get_root().add_child(_light)
	_light.position = Vector3(0, HEIGHT, 0)
	if kind == "spot":
		_light.rotation = Vector3(-PI / 2.0, 0, 0) # (its -Z down, its +X along +X, its +Y along -Z)


func _linear(c: float) -> float:
	return c / 12.92 if c <= 0.04045 else pow((c + 0.055) / 1.055, 2.4)


func _process(_d: float) -> bool:
	_frames += 1
	if _frames == _n:
		# The light's energy for a floor below white without the profile.
		var img := get_root().get_texture().get_image()
		var m := 0.0
		for y in range(0, img.get_height(), 4):
			for x in range(0, img.get_width(), 4):
				m = max(m, _linear(img.get_pixel(x, y).r))
		_light.light_energy = 0.85 / max(m, 1e-4)
	elif _frames == 2 * _n:
		_without = get_root().get_texture().get_image()
		_light.light_projector = _tex
	elif _frames == 3 * _n:
		_compare(get_root().get_texture().get_image())
		return true
	return false


func _compare(p_with: Image) -> void:
	var w := p_with.get_width()
	var h := p_with.get_height()
	var err_img := Image.create_empty(w, h, false, Image.FORMAT_RGB8)
	err_img.fill(Color(0.5, 0.5, 0.5))
	var inv_max := 1.0 / _profile.get_max_candela()
	var errors: Array[float] = []
	var signed := 0.0
	var bands := {} # (per 10 degrees of the vertical angle: sum of |error|, count)
	for y in h:
		for x in w:
			var px := (x + 0.5 - w * 0.5) * VIEW / h
			var pz := (y + 0.5 - h * 0.5) * VIEW / h
			var d := Vector3(px, -HEIGHT, pz).normalized()
			var g := rad_to_deg(acos(clamp(-d.y, -1.0, 1.0)))
			if g > _gmax:
				continue
			var a := _linear(_without.get_pixel(x, y).r)
			if a < 0.04:
				continue
			var c := fposmod(rad_to_deg(atan2(-pz, px)), 360.0)
			var expected := _profile.get_candela_at(g, c) * inv_max
			var e := _linear(p_with.get_pixel(x, y).r) / a - expected
			errors.append(abs(e))
			signed += e
			var b := int(g / 10.0)
			if not bands.has(b):
				bands[b] = [0.0, 0]
			bands[b][0] += abs(e)
			bands[b][1] += 1
			var v: float = clamp(0.5 + e * 5.0, 0.0, 1.0)
			err_img.set_pixel(x, y, Color(v, v, v))
	errors.sort()
	var n := errors.size()
	var mean := 0.0
	for e in errors:
		mean += e
	mean /= max(n, 1)
	print("CHECK pixels=%d mean_abs=%.4f p95=%.4f max=%.4f mean_signed=%.4f (shares of the peak)" % [n, mean, errors[int(n * 0.95)] if n > 0 else 0.0, errors[n - 1] if n > 0 else 0.0, signed / max(n, 1)])
	var keys := bands.keys()
	keys.sort()
	var line := "BANDS"
	for k in keys:
		line += " %d-%d:%.4f" % [k * 10, k * 10 + 10, bands[k][0] / bands[k][1]]
	print(line)
	if _out != "":
		_without.save_png(_out + "_without.png")
		p_with.save_png(_out + "_with.png")
		err_img.save_png(_out + "_error.png")

extends SceneTree
# FellowEngine's IES profile lab (milestone 316, decision 0468): profiled lights in volumetric fog, seen from the side —
# an omni light with a downlight's profile (its beam cut at 35 degrees, a faint halo) and a spot light pointing down
# with an asymmetric profile — over a floor, in a dark room's fog. rendering/fellow/lights/projectors_in_fog off (the
# fog lit as without the profiles) and on, one picture each.
#   godot --path benchmarks/tools/ies -s ies_fog.gd --resolution 960x540 -- --out=<prefix> [--frames=60]
#         (<prefix>_off.png, <prefix>_on.png) [--perf=<frames>: the viewport's GPU time over that many frames, each]
#         [--halves=omni|spot: the check — one light alone in the fog at the camera's height, no floor, the linear
#         tonemapper, with a profile of half its peak below the light's horizontal plane and its peak above (an omni
#         light's nadir down; a spot light pointing away from the camera, the planes C180-C360 below). Every view ray
#         under the horizon stays under the light's plane, so with the setting on its fog is half its fog with the
#         setting off, and over the horizon the same: the ratios printed (rows more than 8 % of the height from the
#         horizon)]
var _n := 60
var _perf := 0
var _frames := 0
var _out := "/tmp/ies_fog"
var _phase := 0
var _gpu := 0.0
var _gpu_n := 0
var _halves := ""
var _off_img: Image


func _init() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			_out = a.substr(6)
		elif a.begins_with("--frames="):
			_n = int(a.substr(9))
		elif a.begins_with("--perf="):
			_perf = int(a.substr(7))
		elif a.begins_with("--halves="):
			_halves = a.substr(9)
	ProjectSettings.set_setting("rendering/fellow/lights/projectors_in_fog", false)

	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0, 0, 0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.02, 0.02, 0.025) if _halves == "" else Color(0, 0, 0)
	env.volumetric_fog_enabled = true
	env.volumetric_fog_density = 0.06
	env.volumetric_fog_albedo = Color(1, 1, 1)
	env.volumetric_fog_length = 20.0
	env.tonemap_mode = Environment.TONE_MAPPER_AGX if _halves == "" else Environment.TONE_MAPPER_LINEAR
	var we := WorldEnvironment.new()
	we.environment = env
	get_root().add_child(we)
	var cam := Camera3D.new()
	get_root().add_child(cam)

	if _halves != "":
		_setup_halves(cam)
		return

	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.6, 0.6, 0.6)
	mat.roughness = 0.9
	var floor_mesh := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(20, 20)
	floor_mesh.mesh = pm
	floor_mesh.material_override = mat
	get_root().add_child(floor_mesh)
	cam.look_at_from_position(Vector3(0, 2.0, 7.5), Vector3(0, 1.5, 0))

	var down := FellowIESProfile.new()
	down.parse(FileAccess.get_file_as_string("profiles/downlight.ies"))
	var dt := FellowIESTexture.new()
	dt.profile = down
	var ol := OmniLight3D.new()
	ol.light_energy = 6.0
	ol.omni_range = 10.0
	ol.light_projector = dt
	ol.shadow_enabled = true
	ol.position = Vector3(-2.0, 3.5, 0)
	get_root().add_child(ol)

	var asym := FellowIESProfile.new()
	asym.parse(FileAccess.get_file_as_string("profiles/asym_full.ies"))
	var st := FellowIESTexture.new()
	st.profile = asym
	st.mode = FellowIESTexture.MODE_SPOT
	st.spot_angle = 50.0
	var sl := SpotLight3D.new()
	sl.light_energy = 6.0
	sl.spot_range = 10.0
	sl.spot_angle = 50.0
	sl.spot_attenuation = 0.0
	sl.light_projector = st
	sl.position = Vector3(2.0, 3.5, 0)
	sl.rotation = Vector3(-PI / 2.0, 0, 0)
	get_root().add_child(sl)


func _setup_halves(p_cam: Camera3D) -> void:
	var p := FellowIESProfile.new()
	var t := FellowIESTexture.new()
	var light: Light3D
	if _halves == "spot":
		# The planes C180-C360 (the spot's -Y side) at half the peak, C0-C180 at the peak.
		p.vertical_angles = PackedFloat32Array([0.0, 90.0])
		p.horizontal_angles = PackedFloat32Array([0.0, 179.0, 181.0, 359.0, 360.0])
		p.candela = PackedFloat32Array([1, 1, 1, 1, 0.5, 0.5, 0.5, 0.5, 1, 1])
		t.mode = FellowIESTexture.MODE_SPOT
		t.spot_angle = 60.0
		var sl := SpotLight3D.new()
		sl.spot_range = 30.0
		sl.spot_angle = 60.0
		sl.spot_attenuation = 0.0
		light = sl
	else:
		# Half the peak below the omni light's horizontal plane (from the nadir to 89 degrees), the peak above.
		p.vertical_angles = PackedFloat32Array([0.0, 89.0, 91.0, 180.0])
		p.horizontal_angles = PackedFloat32Array([0.0])
		p.candela = PackedFloat32Array([0.5, 0.5, 1, 1])
		var ol := OmniLight3D.new()
		ol.omni_range = 30.0
		light = ol
	t.profile = p
	t.resolution = 512
	light.light_energy = 16.0 if _halves == "spot" else 8.0 # (the fog's brightest pixels near 0.6)
	light.light_projector = t
	get_root().add_child(light)
	light.position = Vector3(0, 3.5, 0) # (a spot light pointing along -Z, away from the camera)
	p_cam.look_at_from_position(Vector3(0, 3.5, 8.0), Vector3(0, 3.5, 0))


func _linear(c: float) -> float:
	return c / 12.92 if c <= 0.04045 else pow((c + 0.055) / 1.055, 2.4)


func _ratios(p_off: Image, p_on: Image) -> void:
	var w := p_on.get_width()
	var h := p_on.get_height()
	var margin := int(h * 0.08)
	var sums := [0.0, 0.0, 0.0, 0.0] # (under: off, on; over: off, on)
	var worst := [0.0, 0.0]
	var counts := [0, 0]
	var peak := 0.0
	for y in h:
		for x in range(0, w, 2):
			peak = max(peak, _linear(p_off.get_pixel(x, y).r))
	for y in h:
		var under := y > h / 2 + margin
		var over := y < h / 2 - margin
		if not under and not over:
			continue
		var k := 0 if under else 1
		for x in range(0, w, 2):
			var a := _linear(p_off.get_pixel(x, y).r)
			if a < 0.05 * peak:
				continue
			var b := _linear(p_on.get_pixel(x, y).r)
			sums[k * 2] += a
			sums[k * 2 + 1] += b
			counts[k] += 1
			worst[k] = max(worst[k], abs(b / a - (0.5 if under else 1.0)))
	print("HALVES %s peak=%.3f under: pixels=%d ratio=%.4f (0.5) worst=%.4f over: pixels=%d ratio=%.4f (1.0) worst=%.4f" % [_halves, peak, counts[0], sums[1] / max(sums[0], 1e-6), worst[0], counts[1], sums[3] / max(sums[2], 1e-6), worst[1]])


func _process(_d: float) -> bool:
	_frames += 1
	if _frames == 2:
		RenderingServer.viewport_set_measure_render_time(get_root().get_viewport_rid(), true)
	if _frames > _n and _frames <= _n + _perf:
		_gpu += RenderingServer.viewport_get_measured_render_time_gpu(get_root().get_viewport_rid())
		_gpu_n += 1
	if _frames == _n + _perf:
		var tag := "on" if _phase == 1 else "off"
		if _perf > 0:
			print("PERF %s frames=%d gpu_ms_mean=%.4f" % [tag, _gpu_n, _gpu / max(_gpu_n, 1)])
		var img := get_root().get_texture().get_image()
		img.save_png(_out + "_" + tag + ".png")
		if _phase == 1:
			if _halves != "":
				_ratios(_off_img, img)
			return true
		_off_img = img
		_phase = 1
		_frames = 0
		_gpu = 0.0
		_gpu_n = 0
		ProjectSettings.set_setting("rendering/fellow/lights/projectors_in_fog", true)
	return false

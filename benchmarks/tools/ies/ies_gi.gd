extends SceneTree
# FellowEngine's IES profile lab (milestone 317, decision 0469): a profiled light's light in the global illumination.
# An omni light (or a spot light pointing down) 3 m over a room of a floor and three walls 2 m high — every surface
# under the light's horizontal plane — lit through SDFGI or a baked VoxelGI, no ambient light. The light's profile is
# half its peak below its plane and its peak above, so every surface gets half the light it gets without it — directly
# and, with rendering/fellow/lights/projectors_in_gi on, through the GI's bounces too.
#   godot --path benchmarks/tools/ies -s ies_gi.gd --resolution 640x360 -- --gi=sdfgi|voxelgi --phase=none|off|on
#         --out=<png> [--light=omni|spot] [--frames=150]
# --phase=none: no profile; off: the profile with projectors_in_gi off (stock's GI); on: with it on. Compare with
# ies_gi_compare.py (the pictures' ratios to the one without the profile: 0.5 everywhere when the GI follows).
var _n := 150
var _frames := 0
var _out := "/tmp/ies_gi.png"
var _gi := "sdfgi"
var _phase := "none"
var _kind := "omni"
var _vgi: VoxelGI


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
		elif a.begins_with("--gi="):
			_gi = a.substr(5)
		elif a.begins_with("--phase="):
			_phase = a.substr(8)
		elif a.begins_with("--light="):
			_kind = a.substr(8)
	ProjectSettings.set_setting("rendering/fellow/lights/projectors_in_gi", _phase == "on")

	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0, 0, 0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_DISABLED
	env.reflected_light_source = Environment.REFLECTION_SOURCE_DISABLED
	env.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	if _gi == "sdfgi":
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

	var p := FellowIESProfile.new()
	var t := FellowIESTexture.new()
	var light: Light3D
	if _kind == "spot":
		# The spot pointing down, its cone 80 degrees: every surface within it and under the light's plane; the same
		# profile, half the peak up to 89 degrees from its axis.
		p.vertical_angles = PackedFloat32Array([0.0, 89.0, 91.0, 180.0])
		p.horizontal_angles = PackedFloat32Array([0.0])
		p.candela = PackedFloat32Array([0.5, 0.5, 1, 1])
		t.mode = FellowIESTexture.MODE_SPOT
		t.spot_angle = 80.0
		var sl := SpotLight3D.new()
		sl.spot_angle = 80.0
		sl.spot_attenuation = 0.0
		sl.spot_range = 20.0
		light = sl
	else:
		p.vertical_angles = PackedFloat32Array([0.0, 89.0, 91.0, 180.0])
		p.horizontal_angles = PackedFloat32Array([0.0])
		p.candela = PackedFloat32Array([0.5, 0.5, 1, 1])
		var ol := OmniLight3D.new()
		ol.omni_range = 20.0
		light = ol
	t.profile = p
	light.light_energy = 1.5
	light.light_specular = 0.0
	light.shadow_enabled = true
	if _phase != "none":
		light.light_projector = t
	get_root().add_child(light)
	light.position = Vector3(0, 3.0, 0)
	if _kind == "spot":
		light.rotation = Vector3(-PI / 2.0, 0, 0)

	if _gi == "voxelgi":
		_vgi = VoxelGI.new()
		_vgi.size = Vector3(7.0, 3.6, 7.0)
		_vgi.position = Vector3(0, 1.4, 0)
		_vgi.subdiv = VoxelGI.SUBDIV_128
		get_root().add_child(_vgi)


func _process(_d: float) -> bool:
	_frames += 1
	if _frames == 3 and _vgi:
		_vgi.bake(get_root())
	if _frames == _n:
		get_root().get_texture().get_image().save_png(_out)
		return true
	return false

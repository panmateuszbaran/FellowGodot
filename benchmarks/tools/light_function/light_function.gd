extends SceneTree
# FellowEngine's light function lab (milestone 319, decision 0471): a light's projector drawn every frame by a
# SubViewport (a ViewportTexture: Unreal's light functions), or an AnimatedTexture, against the same picture as an
# ImageTexture. A spot light pointing down (or an omni light, its projector a panorama) over a floor seen at a slant, so
# that the projector's mipmaps are read too. The projector shows pattern A (coloured stripes) until --switch, then
# pattern B (a checker); pictures saved at the frames listed.
#   godot --path benchmarks/tools/light_function -s light_function.gd --resolution 640x360 --fixed-fps 60 --
#         --mode=image|viewport|animated [--light=spot|omni] [--switch=60] [--capture=50,61,62,80] --out=<prefix>
#         (<prefix>_<frame>.png); rendering/fellow/decal_atlas/dynamic_textures and area_light_atlas/dynamic_textures as
#         the project has them (--dynamic=0: off)
# --mode=image: an ImageTexture of the pattern, replaced at the switch (the reference); viewport: a 128 x 128
# SubViewport drawing the pattern with a TextureRect (nearest filter); animated: an AnimatedTexture of the two patterns,
# its frame set at the switch. --light=area (milestone 320, decision 0472): an AreaLight3D of 1.6 x 1 m standing on the
# floor's far side facing the camera — a screen — its area_texture the pattern (the area light atlas, its blurred
# mipmaps read by the lit surfaces' roughness).
const SIZE := 128

var _mode := "image"
var _kind := "spot"
var _switch := 60
var _captures: Array[int] = [50, 61, 62, 80]
var _out := "/tmp/lf"
var _frames := 0
var _a: ImageTexture
var _b: ImageTexture
var _light: Light3D
var _rect: TextureRect
var _anim: AnimatedTexture


func _pattern(p_checker: bool) -> ImageTexture:
	var img := Image.create_empty(SIZE, SIZE * (2 if _kind == "omni" else 1), false, Image.FORMAT_RGBA8)
	for y in img.get_height():
		for x in SIZE:
			var c: Color
			if p_checker:
				c = Color(0.95, 0.85, 0.3) if ((x / 16) + (y / 16)) % 2 == 0 else Color(0.1, 0.2, 0.6)
			else:
				var band := (y / 12) % 3
				c = [Color(0.9, 0.2, 0.2), Color(0.2, 0.9, 0.3), Color(0.95, 0.95, 0.95)][band]
				c = c * (0.4 + 0.6 * float(x) / SIZE)
				c.a = 1.0
			img.set_pixel(x, y, c)
	return ImageTexture.create_from_image(img)


func _init() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--mode="):
			_mode = a.substr(7)
		elif a.begins_with("--light="):
			_kind = a.substr(8)
		elif a.begins_with("--switch="):
			_switch = int(a.substr(9))
		elif a.begins_with("--capture="):
			_captures.clear()
			for f in a.substr(10).split(","):
				_captures.append(int(f))
		elif a.begins_with("--out="):
			_out = a.substr(6)
		elif a == "--dynamic=0":
			ProjectSettings.set_setting("rendering/fellow/decal_atlas/dynamic_textures", false)
			ProjectSettings.set_setting("rendering/fellow/area_light_atlas/dynamic_textures", false)
	_a = _pattern(false)
	_b = _pattern(true)

	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0, 0, 0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.02, 0.02, 0.02)
	var we := WorldEnvironment.new()
	we.environment = env
	get_root().add_child(we)
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.8, 0.8, 0.8)
	mat.roughness = 1.0
	var floor_mesh := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(30, 30)
	floor_mesh.mesh = pm
	floor_mesh.material_override = mat
	get_root().add_child(floor_mesh)
	var cam := Camera3D.new()
	get_root().add_child(cam)
	cam.look_at_from_position(Vector3(0, 2.2, 6.5), Vector3(0, 0, -1.0))

	var projector: Texture2D
	if _mode == "viewport":
		var vp := SubViewport.new()
		vp.size = Vector2i(SIZE, SIZE * (2 if _kind == "omni" else 1))
		vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS
		vp.disable_3d = true
		_rect = TextureRect.new()
		_rect.texture = _a
		_rect.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
		_rect.size = Vector2(vp.size)
		vp.add_child(_rect)
		get_root().add_child(vp)
		projector = vp.get_texture()
	elif _mode == "animated":
		_anim = AnimatedTexture.new()
		_anim.frames = 2
		_anim.set_frame_texture(0, _a)
		_anim.set_frame_texture(1, _b)
		_anim.pause = true
		_anim.current_frame = 0
		projector = _anim
	else:
		projector = _a

	if _kind == "area":
		var al := AreaLight3D.new()
		al.area_size = Vector2(1.6, 1.0)
		al.area_range = 20.0
		al.area_texture = projector
		_light = al
		_light.position = Vector3(0, 0.8, -2.5)
		_light.rotation = Vector3(0, PI, 0) # (lighting towards +Z, the camera's side)
		_light.light_energy = 30.0
		get_root().add_child(_light)
		return
	if _kind == "omni":
		var ol := OmniLight3D.new()
		ol.omni_range = 20.0
		_light = ol
		_light.position = Vector3(0, 2.0, -1.0)
	else:
		var sl := SpotLight3D.new()
		sl.spot_range = 20.0
		sl.spot_angle = 50.0
		sl.spot_attenuation = 0.0
		_light = sl
		_light.position = Vector3(0, 3.0, -1.0)
		_light.rotation = Vector3(-PI / 2.0, 0, 0)
	_light.light_energy = 3.0
	_light.shadow_enabled = true
	_light.light_projector = projector
	get_root().add_child(_light)


func _process(_d: float) -> bool:
	_frames += 1
	if _frames == _switch:
		if _mode == "viewport":
			_rect.texture = _b
		elif _mode == "animated":
			_anim.current_frame = 1
		elif _kind == "area":
			(_light as AreaLight3D).area_texture = _b
		else:
			_light.light_projector = _b
	if _frames in _captures:
		get_root().get_texture().get_image().save_png("%s_%d.png" % [_out, _frames])
	return _frames >= _captures.max()

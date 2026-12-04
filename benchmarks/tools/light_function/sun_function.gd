extends SceneTree
# FellowEngine's light function lab (milestone 321, decision 0473): a sun pointing straight down with a
# FellowLightFunction3D over a white floor seen from above (orthographic). Its texture, 64 x 64 pixels of known grey
# levels repeated every 4 m, should multiply the floor's light by the texture's (linear) value at (x / 4, -z / 4): the
# floor with the light function over the floor without it, pixel by pixel, against the texture sampled there
# (bilinear, repeated), printed as errors.
#   godot --path benchmarks/tools/light_function -s sun_function.gd --resolution 512x512 --fixed-fps 60 --
#         [--out=<prefix>: <prefix>_without.png, _with.png] [--scroll=1: the pattern drifting 0.5 m/s along +X; the
#         shift between frames 60 and 90 measured instead (0.25 m expected)] [--viewport=1: the texture drawn by a
#         SubViewport instead of an ImageTexture]
const VIEW := 7.2
const TILE := 4.0
const SIZE := 64

var _frames := 0
var _out := ""
var _scroll := false
var _viewport := false
var _light: DirectionalLight3D
var _lf: FellowLightFunction3D
var _img: Image
var _without: Image
var _first: Image


func _init() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--out="):
			_out = a.substr(6)
		elif a == "--scroll=1":
			_scroll = true
		elif a == "--viewport=1":
			_viewport = true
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
	pm.size = Vector2(40, 40)
	floor_mesh.mesh = pm
	floor_mesh.material_override = mat
	get_root().add_child(floor_mesh)
	var cam := Camera3D.new()
	cam.projection = Camera3D.PROJECTION_ORTHOGONAL
	cam.size = VIEW
	get_root().add_child(cam)
	cam.look_at_from_position(Vector3(0.37, 10, 0.21), Vector3(0.37, 0, 0.21), Vector3(0, 0, -1))

	_light = DirectionalLight3D.new()
	_light.rotation = Vector3(-PI / 2.0, 0, 0) # (straight down: its +X along +X, its +Y along -Z)
	_light.light_energy = 0.8
	_light.light_specular = 0.0
	get_root().add_child(_light)

	# Grey levels from a formula (smooth across the wrap so that bilinear filtering at the seam is checked too).
	_img = Image.create_empty(SIZE, SIZE, false, Image.FORMAT_RGBA8)
	for y in SIZE:
		for x in SIZE:
			var v := 0.15 + 0.85 * (0.5 + 0.25 * sin(TAU * x / SIZE) + 0.25 * cos(TAU * 2.0 * y / SIZE))
			_img.set_pixel(x, y, Color(v, v, v))
	var tex: Texture2D = ImageTexture.create_from_image(_img)
	if _viewport:
		var vp := SubViewport.new()
		vp.size = Vector2i(SIZE, SIZE)
		vp.disable_3d = true
		vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS
		var rect := TextureRect.new()
		rect.texture = tex
		rect.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
		rect.size = Vector2(SIZE, SIZE)
		vp.add_child(rect)
		get_root().add_child(vp)
		tex = vp.get_texture()
	_lf = FellowLightFunction3D.new()
	_lf.texture = tex
	_lf.size = Vector2(TILE, TILE)
	if _scroll:
		_lf.scroll = Vector2(0.5, 0.0)


func _linear(c: float) -> float:
	return c / 12.92 if c <= 0.04045 else pow((c + 0.055) / 1.055, 2.4)


func _texel(x: int, y: int) -> float:
	return _linear(_img.get_pixel(posmod(x, SIZE), posmod(y, SIZE)).r)


func _sample(u: float, v: float) -> float:
	# Bilinear, repeated, in linear values (the texture is read through its sRGB view).
	var fx := u * SIZE - 0.5
	var fy := v * SIZE - 0.5
	var x0 := floori(fx)
	var y0 := floori(fy)
	var tx := fx - x0
	var ty := fy - y0
	return lerp(lerp(_texel(x0, y0), _texel(x0 + 1, y0), tx), lerp(_texel(x0, y0 + 1), _texel(x0 + 1, y0 + 1), tx), ty)


func _process(_d: float) -> bool:
	_frames += 1
	if _frames == 20:
		_without = get_root().get_texture().get_image()
		_light.add_child(_lf)
	elif _frames == 60:
		var with := get_root().get_texture().get_image()
		if _scroll:
			_first = with
		else:
			_compare(with)
			return true
	elif _frames == 90 and _scroll:
		_shift(_first, get_root().get_texture().get_image())
		return true
	return false


func _compare(p_with: Image) -> void:
	var w := p_with.get_width()
	var h := p_with.get_height()
	var sum := 0.0
	var worst := 0.0
	var n := 0
	for y in range(0, h, 2):
		for x in range(0, w, 2):
			var a := _linear(_without.get_pixel(x, y).r)
			if a < 0.05:
				continue
			var px := 0.37 + (x + 0.5 - w * 0.5) * VIEW / h
			var pz := 0.21 + (y + 0.5 - h * 0.5) * VIEW / h
			var e: float = abs(_linear(p_with.get_pixel(x, y).r) / a - _sample(px / TILE, -pz / TILE))
			sum += e
			worst = max(worst, e)
			n += 1
	print("CHECK %s pixels=%d mean_abs=%.4f max=%.4f (shares of the light)" % ["viewport" if _viewport else "image", n, sum / max(n, 1), worst])
	if _out != "":
		_without.save_png(_out + "_without.png")
		p_with.save_png(_out + "_with.png")


func _shift(p_a: Image, p_b: Image) -> void:
	# The shift along x (pixels) that best matches the middle row of b to a's.
	var h := p_a.get_height()
	var w := p_a.get_width()
	var best := 0
	var best_err := INF
	for s in range(-60, 61):
		var err := 0.0
		for x in range(80, w - 80):
			err += abs(p_b.get_pixel(x, h / 2).r - p_a.get_pixel(x - s, h / 2).r)
		if err < best_err:
			best_err = err
			best = s
	print("SHIFT pixels=%d metres=%.3f (0.25 expected: 0.5 m/s over 30 frames at 60 fps)" % [best, best * VIEW / h])

extends Node3D
## FellowEngine's image regression suite (milestone 447, decision 0605): an alpha-tested texture's coverage at a
## distance. A texture of thin soft strands (built here from a fixed seed: no file), cut at 0.5, on cards receding from 2
## to 24 m from left to right (about mip levels 1 to 5): above with its mipmaps averaged (stock), below with
## Image.preserve_alpha_coverage(0.5). Averaged, the strands' alpha falls under the cut at each smaller level and the far
## cards thin out; kept, they stay as dense.

const SIZE := 256
const CUT := 0.5


func _strands() -> Image:
	var img := Image.create_empty(SIZE, SIZE, false, Image.FORMAT_RGBA8)
	img.fill(Color(0.15, 0.3, 0.08, 0.0))
	var rng := RandomNumberGenerator.new()
	rng.seed = 447
	for s in 90:
		var x0 := rng.randf_range(0.0, SIZE)
		var lean := rng.randf_range(-0.25, 0.25)
		var top := rng.randf_range(0.0, SIZE * 0.5)
		var w := rng.randf_range(0.7, 1.6)
		for y in range(int(top), SIZE):
			var cx := x0 + lean * (y - top)
			for x in range(int(cx - 3.0), int(cx + 4.0)):
				var xx := posmod(x, SIZE)
				var a := exp(-pow((x - cx) / w, 2.0))
				var c := img.get_pixel(xx, y)
				if a > c.a:
					img.set_pixel(xx, y, Color(0.15, 0.3, 0.08, a))
	return img


func _card(p_tex: Texture2D, p_pos: Vector3) -> void:
	var mi := MeshInstance3D.new()
	var q := QuadMesh.new()
	q.size = Vector2(0.5, 0.5)
	mi.mesh = q
	var m := StandardMaterial3D.new()
	m.albedo_texture = p_tex
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_SCISSOR
	m.alpha_scissor_threshold = CUT
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	mi.material_override = m
	mi.position = p_pos
	add_child(mi)


func _ready() -> void:
	var we := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_COLOR
	e.background_color = Color(0.8, 0.82, 0.85)
	we.environment = e
	add_child(we)
	var plain := _strands()
	plain.generate_mipmaps()
	var kept := plain.duplicate() as Image
	kept.preserve_alpha_coverage(CUT)
	var tp := ImageTexture.create_from_image(plain)
	var tk := ImageTexture.create_from_image(kept)
	# Each card at a screen position of its own (in units of the view's tangent), its distance growing to the right.
	var placements := [[1.5, -0.6], [3.0, -0.2], [6.0, 0.1], [12.0, 0.33], [24.0, 0.52]]
	for pl: Array in placements:
		var z: float = pl[0]
		var sx: float = pl[1]
		_card(tp, Vector3(sx * z, 0.2 * z, -z))
		_card(tk, Vector3(sx * z, -0.22 * z, -z))
	var cam := Camera3D.new()
	cam.fov = 50.0
	add_child(cam)
	cam.position = Vector3.ZERO
	cam.current = true

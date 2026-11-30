extends SceneTree
## FellowEngine milestone 287 check: FellowHair3D's light against a matte surface of the same colour.
##
##   godot --path benchmarks/project --fixed-fps 60 --resolution 960x540 -s res://bench/hair_light_check.gd -- --out=<dir>
##       [--light=front|side|top|back|none] [--ambient=<energy>] [--render_mode=ribbons|strands] [--color=r,g,b]
##       [--behind=1] [--shadows=1]
##
## A card (a quad, StandardMaterial3D: the colour, roughness 0.8) and a curtain of straight vertical strands of the same
## colour (FellowHair3D from guide_shapes: not simulated, the colour without variation or root occlusion) side by side in
## one plane facing the camera, lit by one directional light of energy 1 (front: from behind the camera; side: 60 degrees
## from it across the strands; top: 45 degrees above; back: from behind the plane, towards the camera; none: the ambient
## light alone), the environment's ambient light (white, --ambient, 0 by default), the linear tone mapper. --behind=1
## puts a box behind the card and the curtain, between them and a light from behind (what the head is to hair lit from
## behind it). The pictures' mean colour over each, in linear: HAIR_LIGHT {...} (the strands' over the card's).

var args := {}
var out_dir := ""
var frame := 0
var hair: Node3D


func _arg(p_name: String, p_default: String) -> String:
	return args.get(p_name, p_default)


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--") and a.contains("="):
			var kv: PackedStringArray = a.substr(2).split("=", true, 1)
			args[kv[0]] = kv[1]
	out_dir = _arg("out", "user://hair_light_check")
	DirAccess.make_dir_recursive_absolute(out_dir)
	_build.call_deferred()


func _build() -> void:
	var c := _arg("color", "0.25,0.18,0.13").split(",")
	var col := Color(float(c[0]), float(c[1]), float(c[2]))
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0, 0, 0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(1, 1, 1)
	env.ambient_light_energy = float(_arg("ambient", "0"))
	env.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	var we := WorldEnvironment.new()
	we.environment = env
	get_root().add_child(we)
	var light := _arg("light", "side")
	if light != "none":
		var sun := DirectionalLight3D.new()
		sun.light_energy = 1.0
		sun.shadow_enabled = _arg("shadows", "0") == "1"
		get_root().add_child(sun)
		# (a DirectionalLight3D shines along its -Z: towards the plane from the camera's side is -Z)
		var to_light := Vector3(0, 0, 1)
		if light == "side":
			to_light = Vector3(sin(deg_to_rad(60.0)), 0, cos(deg_to_rad(60.0)))
		elif light == "top":
			to_light = Vector3(0, sin(deg_to_rad(45.0)), cos(deg_to_rad(45.0)))
		elif light == "back":
			to_light = Vector3(0.0, 0.2, -1.0).normalized()
		sun.look_at_from_position(Vector3.ZERO, -to_light, Vector3.UP if abs(to_light.y) < 0.99 else Vector3.FORWARD)
	var cam := Camera3D.new()
	cam.fov = 30.0
	cam.position = Vector3(0, 0, 2.0)
	get_root().add_child(cam)
	# The card.
	var card := MeshInstance3D.new()
	var quad := QuadMesh.new()
	quad.size = Vector2(0.4, 0.4)
	card.mesh = quad
	card.position = Vector3(-0.25, 0, 0)
	var m := StandardMaterial3D.new()
	m.albedo_color = col
	m.roughness = 0.8
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	card.material_override = m
	get_root().add_child(card)
	if _arg("behind", "0") == "1":
		var box := MeshInstance3D.new()
		var bm := BoxMesh.new()
		bm.size = Vector3(1.2, 0.8, 0.1)
		box.mesh = bm
		box.position = Vector3(0, 0, -0.15)
		var gm := StandardMaterial3D.new()
		gm.albedo_color = Color(0, 0, 0)
		box.material_override = gm
		get_root().add_child(box)
	# The curtain: guides 4 mm apart, straight down 0.4 m, in the plane z = 0.
	var pts := PackedVector3Array()
	var guides := 101
	for i in guides:
		var x := 0.05 + 0.4 * float(i) / float(guides - 1)
		for k in 4:
			pts.append(Vector3(x, 0.2 - 0.4 * float(k) / 3.0, 0.0))
	hair = ClassDB.instantiate(&"FellowHair3D")
	hair.set("scalp_center", Vector3(0.25, 1.0, -1.0))
	hair.set("scalp_radius", 0.01)
	hair.set("segments", 3)
	hair.set("guide_shape_points", 4)
	hair.set("guide_shapes", pts)
	hair.set("strand_count", int(_arg("strands", "40000")))
	hair.set("spread", 1.0)
	hair.set("length_variation", 0.0)
	hair.set("simulating", false)
	hair.set("lod_distance", 0.0)
	hair.set("root_color", col)
	hair.set("tip_color", col)
	hair.set("color_variation", 0.0)
	hair.set("root_occlusion", 0.0)
	hair.set("self_shadow", 0.0)
	if _arg("render_mode", "strands") == "strands":
		hair.set("render_mode", 1)
	get_root().add_child(hair)


func _process(_delta: float) -> bool:
	frame += 1
	if frame == 30:
		RenderingServer.frame_post_draw.connect(_capture, CONNECT_ONE_SHOT)
	return false


func _mean(p_img: Image, p_rect: Rect2i) -> Color:
	var s := Color(0, 0, 0, 0)
	var n := 0
	for y in range(p_rect.position.y, p_rect.end.y, 2):
		for x in range(p_rect.position.x, p_rect.end.x, 2):
			var c := p_img.get_pixel(x, y).srgb_to_linear()
			s += Color(c.r, c.g, c.b, 0)
			n += 1
	return s / float(maxi(n, 1))


func _capture() -> void:
	var img := get_root().get_texture().get_image()
	img.save_png("%s/hair_light_%s_%s.png" % [out_dir, _arg("light", "side"), _arg("render_mode", "strands")])
	var cam := get_root().get_camera_3d()
	var size := img.get_size()
	# The middle 60 % of each (their corners projected).
	var rects := []
	for cx in [-0.25, 0.25]:
		var a := cam.unproject_position(Vector3(cx - 0.12, 0.12, 0))
		var b := cam.unproject_position(Vector3(cx + 0.12, -0.12, 0))
		rects.append(Rect2i(Vector2i(a), Vector2i(b - a)).intersection(Rect2i(Vector2i.ZERO, size)))
	var card := _mean(img, rects[0])
	var strands := _mean(img, rects[1])
	var lum := func(c: Color) -> float: return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b
	var result := {
		"light": _arg("light", "side"), "render_mode": _arg("render_mode", "strands"), "ambient": float(_arg("ambient", "0")),
		"behind": _arg("behind", "0") == "1",
		"card": [snappedf(card.r, 0.0001), snappedf(card.g, 0.0001), snappedf(card.b, 0.0001)],
		"hair": [snappedf(strands.r, 0.0001), snappedf(strands.g, 0.0001), snappedf(strands.b, 0.0001)],
		"ratio": snappedf(lum.call(strands) / maxf(lum.call(card), 1e-5), 0.001),
	}
	print("HAIR_LIGHT ", JSON.stringify(result))
	quit()

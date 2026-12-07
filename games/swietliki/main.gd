extends Node3D
## Świetliki: collect twelve fireflies in a night valley before the lantern goes out; avoid the wisps.
## Everything is built here from code (the same design as the Three.js version of the comparison).

const POND := Vector3(6, 0, -4)
const POND_R := 11.0
const FLIES := 12
const LAMP_SECONDS := 75.0
const PR := 0.38

var rng := RandomNumberGenerator.new()
var water_y := 0.0
var posts: Array = [] # {x, z, r, top, crown}
var boxes: Array = [] # {x0, x1, z0, z1, top}
var spots: Array[Vector3] = []

var player: CharacterBody3D
var lamp_light: OmniLight3D
var lamp_mesh: MeshInstance3D
var cam: Camera3D
var flies: Array = [] # {node, home, t, got}
var wisps: Array = [] # {node, motes, target, t}
var sparks: GPUParticles3D

var mode := "title"
var got := 0
var lives := 3
var lamp := 100.0
var play_time := 0.0
var inv := 0.0
var cam_yaw := 0.6
var facing := 0.0

var ui_count: Label
var ui_hearts: Label
var ui_lamp: ProgressBar
var ui_hud: Control
var ui_right: Control
var ui_title: Control
var ui_end: Control
var ui_end_title: Label
var ui_end_text: Label

var glow_tex: GradientTexture2D


static func smooth(a: float, b: float, x: float) -> float:
	var t := clampf((x - a) / (b - a), 0.0, 1.0)
	return t * t * (3.0 - 2.0 * t)


static func height(x: float, z: float) -> float:
	var r := Vector2(x, z).length()
	var h := sin(x * 0.08) * 1.6 + cos(z * 0.07) * 1.4 + sin((x + z) * 0.13) * 0.6 + cos(x * 0.21 - z * 0.17) * 0.35
	h -= (1.0 - smooth(0.0, POND_R, Vector2(x - POND.x, z - POND.z).length())) * 2.8
	h += smooth(40.0, 57.0, r) * 14.0
	return h


func _ready() -> void:
	rng.seed = 20261207
	water_y = height(POND.x, POND.z) + 0.75
	glow_tex = _radial(Color(1, 1, 1, 1), Color(1, 1, 1, 0.45))
	_environment()
	_terrain()
	_props()
	_player()
	_fireflies()
	_wisps()
	_ui()
	_reset()
	_layout()
	_show("title")


# ---------- look ----------
func _environment() -> void:
	var env := Environment.new()
	var sky := Sky.new()
	var sky_mat := ShaderMaterial.new()
	var sh := Shader.new()
	sh.code = """shader_type sky;
float hash(vec3 p){ p = fract(p * 0.3183099 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
void sky(){
	float t = clamp(EYEDIR.y * 1.4 + 0.1, 0.0, 1.0);
	vec3 c = mix(vec3(0.07, 0.12, 0.22), vec3(0.012, 0.02, 0.05), t);
	vec3 d = normalize(EYEDIR) * 220.0;
	float s = step(0.996, hash(floor(d))) * smoothstep(0.0, 0.25, EYEDIR.y);
	c += vec3(0.8, 0.86, 1.0) * s * 1.6;
	vec3 moon = normalize(vec3(-0.5, 0.75, -0.45));
	float m = max(dot(normalize(EYEDIR), moon), 0.0);
	c += vec3(0.75, 0.82, 1.0) * (smoothstep(0.9993, 0.9996, m) * 6.0 + pow(m, 300.0) * 0.6);
	COLOR = c;
}"""
	sky_mat.shader = sh
	sky.sky_material = sky_mat
	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.23, 0.32, 0.55)
	env.ambient_light_energy = 0.55
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.tonemap_exposure = 1.25
	env.fog_enabled = true
	env.fog_light_color = Color(0.07, 0.11, 0.2)
	env.fog_density = 0.02
	env.fog_sky_affect = 0.15
	env.volumetric_fog_enabled = true
	env.volumetric_fog_density = 0.012
	env.volumetric_fog_albedo = Color(0.6, 0.68, 0.9)
	env.volumetric_fog_length = 48.0
	env.glow_enabled = true
	env.glow_intensity = 0.9
	env.glow_bloom = 0.08
	env.glow_hdr_threshold = 0.9
	env.glow_blend_mode = Environment.GLOW_BLEND_MODE_ADDITIVE
	env.ssao_enabled = true
	env.sdfgi_enabled = true
	env.sdfgi_use_occlusion = true
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)
	var moon := DirectionalLight3D.new()
	moon.light_color = Color(0.66, 0.75, 1.0)
	moon.light_energy = 0.9
	moon.shadow_enabled = true
	moon.directional_shadow_max_distance = 60.0
	moon.look_at_from_position(Vector3.ZERO, -Vector3(-0.5, 0.75, -0.45), Vector3.UP)
	add_child(moon)


func _radial(inner: Color, mid: Color) -> GradientTexture2D:
	var g := Gradient.new()
	g.set_color(0, inner)
	g.set_color(1, Color(mid.r, mid.g, mid.b, 0.0))
	g.add_point(0.25, mid)
	var t := GradientTexture2D.new()
	t.gradient = g
	t.fill = GradientTexture2D.FILL_RADIAL
	t.fill_from = Vector2(0.5, 0.5)
	t.fill_to = Vector2(1.0, 0.5)
	t.width = 128
	t.height = 128
	return t


func _glow(color: Color, size: float, energy := 1.0) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	var q := QuadMesh.new()
	q.size = Vector2(size, size)
	m.mesh = q
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	mat.albedo_texture = glow_tex
	mat.albedo_color = Color(color.r * energy, color.g * energy, color.b * energy, 1.0)
	mat.disable_receive_shadows = true
	m.material_override = mat
	m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return m


func _mat(c: Color, rough := 0.9, flat := false) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.roughness = rough
	if flat:
		m.shading_mode = BaseMaterial3D.SHADING_MODE_PER_VERTEX
	return m


# ---------- world ----------
func _terrain() -> void:
	var n := 141
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var data := PackedFloat32Array()
	data.resize(n * n)
	for j in n:
		for i in n:
			data[j * n + i] = height(i - 70.0, j - 70.0)
	var rim_c := Color(0.2, 0.21, 0.25)
	var wet_c := Color(0.11, 0.12, 0.1)
	for j in n - 1:
		for i in n - 1:
			var quad := [Vector2i(i, j), Vector2i(i + 1, j), Vector2i(i + 1, j + 1), Vector2i(i, j), Vector2i(i + 1, j + 1), Vector2i(i, j + 1)]
			for q in quad:
				var x: float = q.x - 70.0
				var z: float = q.y - 70.0
				var c := Color(0.09 + 0.05 * sin(x * 0.3 + z * 0.2), 0.19 + 0.04 * sin(z * 0.27), 0.12)
				c = c.lerp(rim_c, smooth(42.0, 54.0, Vector2(x, z).length()))
				c = c.lerp(wet_c, (1.0 - smooth(POND_R - 1.0, POND_R + 2.0, Vector2(x - POND.x, z - POND.z).length())) * 0.8)
				st.set_color(c)
				st.add_vertex(Vector3(x, data[q.y * n + q.x], z))
	st.generate_normals()
	var mi := MeshInstance3D.new()
	mi.mesh = st.commit()
	var mat := _mat(Color.WHITE, 0.95)
	mat.vertex_color_use_as_albedo = true
	mi.material_override = mat
	add_child(mi)
	var body := StaticBody3D.new()
	var cs := CollisionShape3D.new()
	var hm := HeightMapShape3D.new()
	hm.map_width = n
	hm.map_depth = n
	hm.map_data = data
	cs.shape = hm
	body.add_child(cs)
	add_child(body)
	# the pond
	var w := MeshInstance3D.new()
	var disc := CylinderMesh.new()
	disc.top_radius = POND_R + 1.5
	disc.bottom_radius = POND_R + 1.5
	disc.height = 0.02
	disc.radial_segments = 64
	w.mesh = disc
	var wm := StandardMaterial3D.new()
	wm.albedo_color = Color(0.055, 0.165, 0.27, 0.86)
	wm.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	wm.roughness = 0.05
	wm.metallic = 0.3
	w.material_override = wm
	w.position = Vector3(POND.x, water_y, POND.z)
	add_child(w)


func _static_box(center: Vector3, size: Vector3, mat: Material) -> void:
	var body := StaticBody3D.new()
	body.position = center
	var cs := CollisionShape3D.new()
	var bs := BoxShape3D.new()
	bs.size = size
	cs.shape = bs
	body.add_child(cs)
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = size
	mi.mesh = bm
	mi.material_override = mat
	body.add_child(mi)
	add_child(body)


func _platform(cx: float, cz: float, s: float, h: float, dir: Vector2, stone: Material) -> void:
	var g := height(cx, cz)
	var top := g + h
	var bottom := minf(minf(height(cx - s / 2, cz - s / 2), height(cx + s / 2, cz + s / 2)), g) - 1.5
	_static_box(Vector3(cx, (top + bottom) / 2, cz), Vector3(s, top - bottom, s), stone)
	boxes.append({"x0": cx - s / 2, "x1": cx + s / 2, "z0": cz - s / 2, "z1": cz + s / 2, "top": top})
	var steps := ceili(h / 1.1)
	for i in range(1, steps + 1):
		var d := s / 2 + i * 1.3 - 0.4
		var x := cx + dir.x * d
		var z := cz + dir.y * d
		var t := top - i * (h / (steps + 1)) - 0.05
		var b := height(x, z) - 1.5
		var sx := 1.4 if dir.x != 0 else 2.4
		var sz := 1.4 if dir.y != 0 else 2.4
		_static_box(Vector3(x, (t + b) / 2, z), Vector3(sx, t - b, sz), stone)
		boxes.append({"x0": x - sx / 2, "x1": x + sx / 2, "z0": z - sz / 2, "z1": z + sz / 2, "top": t})
	for i in 4:
		var a := i * PI / 2 + 0.6
		var cyl := MeshInstance3D.new()
		var cm := CylinderMesh.new()
		cm.top_radius = 0.22
		cm.bottom_radius = 0.26
		cm.height = 0.9 + (i % 2) * 0.5
		cm.radial_segments = 7
		cyl.mesh = cm
		cyl.material_override = stone
		cyl.position = Vector3(cx + cos(a) * s * 0.42, top + cm.height / 2, cz + sin(a) * s * 0.42)
		add_child(cyl)
	spots.append(Vector3(cx, top + 1.1, cz))


func _clear(x: float, z: float) -> bool:
	if Vector2(x - POND.x, z - POND.z).length() < POND_R + 2 or Vector2(x, z).length() < 7 or Vector2(x, z).length() > 46:
		return false
	for b in boxes:
		if x > b.x0 - 3 and x < b.x1 + 3 and z > b.z0 - 3 and z < b.z1 + 3:
			return false
	for p in posts:
		if Vector2(x - p.x, z - p.z).length() < 3:
			return false
	return true


func _props() -> void:
	var stone := _mat(Color(0.42, 0.44, 0.49), 0.9)
	_platform(-18, 12, 6, 2.6, Vector2(1, 0), stone)
	_platform(21, 17, 5, 3.0, Vector2(0, -1), stone)
	_platform(-9, -25, 6, 2.2, Vector2(0, 1), stone)
	for p in [[-26, -6, 3.6], [14, -22, 2.8], [28, -4, 4.2], [-4, 26, 3.2], [-30, 22, 2.6], [9, 9, 1.25]]:
		var x: float = p[0]
		var z: float = p[1]
		var h: float = p[2]
		var g := height(x, z)
		var body := StaticBody3D.new()
		body.position = Vector3(x, g + h / 2 - 0.75, z)
		var cs := CollisionShape3D.new()
		var shape := CylinderShape3D.new()
		shape.radius = 0.7
		shape.height = h + 1.5
		cs.shape = shape
		body.add_child(cs)
		var mi := MeshInstance3D.new()
		var cm := CylinderMesh.new()
		cm.top_radius = 0.62
		cm.bottom_radius = 0.75
		cm.height = h + 1.5
		cm.radial_segments = 9
		mi.mesh = cm
		mi.material_override = stone
		body.add_child(mi)
		add_child(body)
		posts.append({"x": x, "z": z, "r": 0.7, "top": g + h, "crown": 0.0})
		if h < 1.4:
			spots.append(Vector3(x, g + h + 1.0, z))
	# trees: trunks and three layers of crown, instanced; a cylinder to bump into
	var trunk_mm := MultiMesh.new()
	trunk_mm.transform_format = MultiMesh.TRANSFORM_3D
	var tm := CylinderMesh.new()
	tm.top_radius = 0.22
	tm.bottom_radius = 0.32
	tm.height = 2.0
	tm.radial_segments = 6
	trunk_mm.mesh = tm
	var leaf_mm := MultiMesh.new()
	leaf_mm.transform_format = MultiMesh.TRANSFORM_3D
	var lm := CylinderMesh.new()
	lm.top_radius = 0.0
	lm.bottom_radius = 1.6
	lm.height = 2.6
	lm.radial_segments = 7
	leaf_mm.mesh = lm
	var trees: Array[Transform3D] = []
	var leaves: Array[Transform3D] = []
	var k := 0
	while trees.size() < 64 and k < 2000:
		k += 1
		var x := rng.randf() * 100 - 50
		var z := rng.randf() * 100 - 50
		if not _clear(x, z):
			continue
		var s := 0.8 + rng.randf() * 0.7
		var g := height(x, z)
		var basis := Basis(Vector3.UP, rng.randf() * TAU).scaled(Vector3(s, s, s))
		trees.append(Transform3D(basis, Vector3(x, g + s, z)))
		for j in 3:
			var k2 := 1.15 - j * 0.28
			leaves.append(Transform3D(Basis(Vector3.UP, rng.randf() * TAU).scaled(Vector3(s * k2, s * k2, s * k2)), Vector3(x, g + s * (2.0 + j * 1.25), z)))
		posts.append({"x": x, "z": z, "r": 0.38 * s, "top": g + 9.0, "crown": 1.8 * s})
		var body := StaticBody3D.new()
		body.position = Vector3(x, g + 2.0, z)
		var cs := CollisionShape3D.new()
		var cyl := CylinderShape3D.new()
		cyl.radius = 0.38 * s
		cyl.height = 4.0
		cs.shape = cyl
		body.add_child(cs)
		add_child(body)
	trunk_mm.instance_count = trees.size()
	for i in trees.size():
		trunk_mm.set_instance_transform(i, trees[i])
	leaf_mm.instance_count = leaves.size()
	for i in leaves.size():
		leaf_mm.set_instance_transform(i, leaves[i])
	var tmi := MultiMeshInstance3D.new()
	tmi.multimesh = trunk_mm
	tmi.material_override = _mat(Color(0.23, 0.16, 0.12), 1.0)
	add_child(tmi)
	var lmi := MultiMeshInstance3D.new()
	lmi.multimesh = leaf_mm
	lmi.material_override = _mat(Color(0.09, 0.22, 0.15), 0.9, true)
	add_child(lmi)
	# rocks
	var rock_mm := MultiMesh.new()
	rock_mm.transform_format = MultiMesh.TRANSFORM_3D
	var rm := SphereMesh.new()
	rm.radial_segments = 6
	rm.rings = 3
	rock_mm.mesh = rm
	var rocks: Array[Transform3D] = []
	k = 0
	while rocks.size() < 26 and k < 2000:
		k += 1
		var x := rng.randf() * 96 - 48
		var z := rng.randf() * 96 - 48
		if not _clear(x, z):
			continue
		var s := 0.4 + rng.randf() * 0.9
		rocks.append(Transform3D(Basis.from_euler(Vector3(rng.randf(), rng.randf() * 6, rng.randf())).scaled(Vector3(s * 2.6, s * 2, s * 2)), Vector3(x, height(x, z) + s * 0.3, z)))
		if s > 0.8:
			posts.append({"x": x, "z": z, "r": s * 1.1, "top": height(x, z) + s * 0.9, "crown": 0.0})
			var body := StaticBody3D.new()
			body.position = Vector3(x, height(x, z), z)
			var cs := CollisionShape3D.new()
			var sp := SphereShape3D.new()
			sp.radius = s * 1.05
			cs.shape = sp
			body.add_child(cs)
			add_child(body)
	rock_mm.instance_count = rocks.size()
	for i in rocks.size():
		rock_mm.set_instance_transform(i, rocks[i])
	var rmi := MultiMeshInstance3D.new()
	rmi.multimesh = rock_mm
	rmi.material_override = _mat(Color(0.35, 0.36, 0.4), 0.95, true)
	add_child(rmi)
	# grass blades
	var grass_mm := MultiMesh.new()
	grass_mm.transform_format = MultiMesh.TRANSFORM_3D
	var gm := CylinderMesh.new()
	gm.top_radius = 0.0
	gm.bottom_radius = 0.05
	gm.height = 0.5
	gm.radial_segments = 3
	gm.rings = 0
	grass_mm.mesh = gm
	grass_mm.instance_count = 2200
	for i in 2200:
		var x := rng.randf() * 92 - 46
		var z := rng.randf() * 92 - 46
		var s := 0.6 + rng.randf()
		if Vector2(x - POND.x, z - POND.z).length() < POND_R or Vector2(x, z).length() > 44:
			s = 0.001
		grass_mm.set_instance_transform(i, Transform3D(Basis.from_euler(Vector3(rng.randf() * 0.4 - 0.2, 0, rng.randf() * 0.4 - 0.2)).scaled(Vector3(s, s, s)), Vector3(x, height(x, z) + 0.2, z)))
	var gmi := MultiMeshInstance3D.new()
	gmi.multimesh = grass_mm
	gmi.material_override = _mat(Color(0.17, 0.35, 0.2), 1.0)
	gmi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(gmi)


# ---------- player ----------
func _player() -> void:
	player = CharacterBody3D.new()
	player.floor_snap_length = 0.45
	var cs := CollisionShape3D.new()
	var cap := CapsuleShape3D.new()
	cap.radius = PR
	cap.height = 1.75
	cs.shape = cap
	cs.position.y = 0.875
	player.add_child(cs)
	var vis := Node3D.new()
	vis.name = "Visual"
	player.add_child(vis)
	var cloak := _mat(Color(0.18, 0.36, 0.56), 0.8)
	var body := MeshInstance3D.new()
	var bm := CapsuleMesh.new()
	bm.radius = 0.34
	bm.height = 1.43
	body.mesh = bm
	body.material_override = cloak
	body.position.y = 0.72
	vis.add_child(body)
	var head := MeshInstance3D.new()
	var hm := SphereMesh.new()
	hm.radius = 0.27
	hm.height = 0.54
	head.mesh = hm
	head.material_override = _mat(Color(0.95, 0.79, 0.65), 0.7)
	head.position.y = 1.52
	vis.add_child(head)
	var hood := MeshInstance3D.new()
	var hd := CylinderMesh.new()
	hd.top_radius = 0.0
	hd.bottom_radius = 0.33
	hd.height = 0.55
	hood.mesh = hd
	hood.material_override = cloak
	hood.position.y = 1.78
	vis.add_child(hood)
	lamp_mesh = MeshInstance3D.new()
	var lm := SphereMesh.new()
	lm.radius = 0.11
	lm.height = 0.22
	lamp_mesh.mesh = lm
	var lmat := StandardMaterial3D.new()
	lmat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	lmat.albedo_color = Color(1.0, 0.77, 0.42)
	lamp_mesh.material_override = lmat
	lamp_mesh.position = Vector3(0.42, 0.75, 0.15)
	vis.add_child(lamp_mesh)
	var halo := _glow(Color(1.0, 0.8, 0.45), 1.4, 0.9)
	halo.position = lamp_mesh.position
	vis.add_child(halo)
	lamp_light = OmniLight3D.new()
	lamp_light.light_color = Color(1.0, 0.65, 0.3)
	lamp_light.omni_range = 13.0
	lamp_light.omni_attenuation = 1.0
	lamp_light.shadow_enabled = true
	lamp_light.shadow_caster_mask = 1 # the player's own meshes (layer 2) cast the moon's shadow, not the lantern's
	lamp_light.position = Vector3(0.42, 0.9, 0.15)
	for m in vis.get_children():
		if m is GeometryInstance3D:
			m.layers = 2
	vis.add_child(lamp_light)
	add_child(player)
	cam = Camera3D.new()
	cam.fov = 55.0
	cam.far = 600.0
	add_child(cam)


# ---------- fireflies, sparks ----------
func _fireflies() -> void:
	var pts: Array[Vector3] = spots.duplicate()
	var k := 0
	while pts.size() < FLIES and k < 3000:
		k += 1
		var x := rng.randf() * 80 - 40
		var z := rng.randf() * 80 - 40
		if not _clear(x, z):
			continue
		var near := false
		for s in pts:
			if Vector2(s.x - x, s.z - z).length() < 11:
				near = true
				break
		if not near:
			pts.append(Vector3(x, height(x, z) + 1.3, z))
	var core_mat := StandardMaterial3D.new()
	core_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	core_mat.albedo_color = Color(1.0, 0.95, 0.66)
	var core_mesh := SphereMesh.new()
	core_mesh.radius = 0.13
	core_mesh.height = 0.26
	for p in pts:
		var n := Node3D.new()
		var core := MeshInstance3D.new()
		core.mesh = core_mesh
		core.material_override = core_mat
		n.add_child(core)
		n.add_child(_glow(Color(1.0, 0.82, 0.35), 2.2, 1.0))
		n.add_child(_glow(Color(1.0, 0.95, 0.75), 0.7, 1.5))
		var l := OmniLight3D.new()
		l.light_color = Color(1.0, 0.85, 0.4)
		l.light_energy = 0.8
		l.omni_range = 3.5
		n.add_child(l)
		n.position = p
		add_child(n)
		flies.append({"node": n, "home": p, "t": rng.randf() * 6.0, "got": false})
	sparks = GPUParticles3D.new()
	sparks.amount = 60
	sparks.lifetime = 1.2
	sparks.one_shot = true
	sparks.explosiveness = 1.0
	sparks.emitting = false
	var pm := ParticleProcessMaterial.new()
	pm.direction = Vector3.UP
	pm.spread = 180.0
	pm.initial_velocity_min = 2.0
	pm.initial_velocity_max = 5.0
	pm.gravity = Vector3(0, -3, 0)
	pm.scale_min = 0.6
	pm.scale_max = 1.2
	sparks.process_material = pm
	var spark := _glow(Color(1.0, 0.85, 0.4), 0.14, 2.0)
	(spark.material_override as StandardMaterial3D).billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	sparks.draw_pass_1 = spark.mesh
	sparks.material_override = spark.material_override
	spark.free()
	add_child(sparks)


# ---------- wisps ----------
func _wisps() -> void:
	var dark := StandardMaterial3D.new()
	dark.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	dark.albedo_color = Color(0.16, 0.06, 0.32)
	var core_mesh := SphereMesh.new()
	core_mesh.radius = 0.32
	core_mesh.height = 0.64
	for i in 3:
		var n := Node3D.new()
		var core := MeshInstance3D.new()
		core.mesh = core_mesh
		core.material_override = dark
		n.add_child(core)
		n.add_child(_glow(Color(0.55, 0.35, 1.0), 3.4, 0.9))
		var l := OmniLight3D.new()
		l.light_color = Color(0.55, 0.35, 1.0)
		l.light_energy = 1.2
		l.omni_range = 5.0
		n.add_child(l)
		var motes: Array = []
		for j in 3:
			var m := _glow(Color(0.75, 0.6, 1.0), 0.6, 1.2)
			n.add_child(m)
			motes.append(m)
		add_child(n)
		wisps.append({"node": n, "motes": motes, "target": Vector3.ZERO, "t": rng.randf() * 9.0})


func _pick_target(w: Dictionary) -> void:
	var a := rng.randf() * TAU
	var r := 8.0 + rng.randf() * 30.0
	w.target = Vector3(cos(a) * r, 0, sin(a) * r)


# ---------- UI ----------
func _label(text: String, size: int, color := Color(0.91, 0.93, 0.99)) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.add_theme_constant_override("outline_size", 6)
	l.add_theme_color_override("font_outline_color", Color(0.03, 0.05, 0.11, 0.85))
	return l


func _panel() -> PanelContainer:
	var p := PanelContainer.new()
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0.03, 0.05, 0.11, 0.62)
	sb.border_color = Color(1, 1, 1, 0.12)
	sb.set_border_width_all(1)
	sb.set_corner_radius_all(14)
	sb.content_margin_left = 14
	sb.content_margin_right = 14
	sb.content_margin_top = 8
	sb.content_margin_bottom = 8
	p.add_theme_stylebox_override("panel", sb)
	return p


func _screen(lines: Array, button: String) -> Control:
	var root := Control.new()
	root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var bg := ColorRect.new()
	bg.color = Color(0.027, 0.05, 0.11, 0.6)
	bg.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	root.add_child(bg)
	var box := VBoxContainer.new()
	box.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	box.grow_horizontal = Control.GROW_DIRECTION_BOTH
	box.grow_vertical = Control.GROW_DIRECTION_BOTH
	box.alignment = BoxContainer.ALIGNMENT_CENTER
	box.add_theme_constant_override("separation", 14)
	root.add_child(box)
	for l in lines:
		(l as Label).horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		box.add_child(l)
	var b := Button.new()
	b.text = button
	b.add_theme_font_size_override("font_size", 20)
	b.add_theme_color_override("font_color", Color(0.1, 0.07, 0.02))
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(1.0, 0.84, 0.35)
	sb.set_corner_radius_all(14)
	sb.content_margin_left = 28
	sb.content_margin_right = 28
	sb.content_margin_top = 12
	sb.content_margin_bottom = 12
	b.add_theme_stylebox_override("normal", sb)
	var sbh := sb.duplicate()
	sbh.bg_color = Color(1.0, 0.9, 0.5)
	b.add_theme_stylebox_override("hover", sbh)
	b.add_theme_stylebox_override("pressed", sbh)
	b.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	b.pressed.connect(_start)
	box.add_child(b)
	return root


func _ui() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)
	ui_hud = Control.new()
	ui_hud.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	ui_hud.mouse_filter = Control.MOUSE_FILTER_IGNORE
	layer.add_child(ui_hud)
	var left := _panel()
	left.position = Vector2(16, 12)
	var hb := HBoxContainer.new()
	hb.add_theme_constant_override("separation", 14)
	ui_count = _label("Świetliki 0 / 12", 20)
	ui_hearts = _label("♥♥♥", 20, Color(1.0, 0.42, 0.54))
	hb.add_child(ui_count)
	hb.add_child(ui_hearts)
	left.add_child(hb)
	ui_hud.add_child(left)
	var right := _panel()
	ui_right = right
	right.custom_minimum_size = Vector2(220, 0)
	get_viewport().size_changed.connect(_layout)
	var vb := VBoxContainer.new()
	var lab := _label("Latarnia", 13, Color(0.6, 0.65, 0.78))
	lab.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	vb.add_child(lab)
	ui_lamp = ProgressBar.new()
	ui_lamp.show_percentage = false
	ui_lamp.custom_minimum_size = Vector2(190, 12)
	var bg := StyleBoxFlat.new()
	bg.bg_color = Color(1, 1, 1, 0.1)
	bg.set_corner_radius_all(6)
	var fill := StyleBoxFlat.new()
	fill.bg_color = Color(1.0, 0.68, 0.26)
	fill.set_corner_radius_all(6)
	ui_lamp.add_theme_stylebox_override("background", bg)
	ui_lamp.add_theme_stylebox_override("fill", fill)
	vb.add_child(ui_lamp)
	right.add_child(vb)
	ui_hud.add_child(right)
	ui_title = _screen([
		_label("Świetliki", 84, Color(1.0, 0.84, 0.35)),
		_label("Zbierz dwanaście świetlików, zanim zgaśnie latarnia.\nOmijaj fioletowe błędne ogniki.", 19, Color(0.79, 0.83, 0.93)),
		_label("WASD / strzałki: ruch    Spacja: skok    Shift: bieg    Q / E: kamera", 16, Color(0.79, 0.83, 0.93)),
	], "Zacznij (Enter)")
	layer.add_child(ui_title)
	ui_end_title = _label("Dolina rozświetlona!", 56, Color(1.0, 0.84, 0.35))
	ui_end_text = _label("", 19, Color(0.79, 0.83, 0.93))
	ui_end = _screen([ui_end_title, ui_end_text], "Jeszcze raz (R)")
	layer.add_child(ui_end)


func _layout() -> void:
	# the lantern panel at the top right; under the counter when the window is too narrow for both
	var w := get_viewport().get_visible_rect().size.x
	ui_right.position = Vector2(16, 64) if w < 560 else Vector2(w - 236, 12)


func _hud() -> void:
	ui_count.text = "Świetliki %d / 12" % got
	ui_hearts.text = "♥".repeat(lives) + "♡".repeat(3 - lives)
	ui_lamp.value = maxf(lamp, 0.0)


func _show(m: String) -> void:
	mode = m
	ui_title.visible = m == "title"
	ui_end.visible = m == "end"
	ui_hud.visible = m != "title"


# ---------- flow ----------
func _reset() -> void:
	got = 0
	lives = 3
	lamp = 100.0
	play_time = 0.0
	inv = 0.0
	cam_yaw = 0.6
	player.velocity = Vector3.ZERO
	player.position = Vector3(-2, height(-2, 6) + 0.05, 6)
	for f in flies:
		f.got = false
		f.node.visible = true
		f.node.position = f.home
	for i in wisps.size():
		var a := i * 2.1 + 1.0
		wisps[i].node.position = Vector3(cos(a) * 28, height(cos(a) * 28, sin(a) * 28) + 1.3, sin(a) * 28)
		_pick_target(wisps[i])
	cam.position = player.position + Vector3(10, 6, 10)
	_hud()


func _start() -> void:
	_reset()
	_show("play")


func _finish(win: bool) -> void:
	_show("end")
	ui_end_title.text = "Dolina rozświetlona!" if win else "Ciemność…"
	ui_end_title.add_theme_color_override("font_color", Color(1.0, 0.84, 0.35) if win else Color(0.73, 0.65, 1.0))
	if win:
		ui_end_text.text = "Wszystkie świetliki zebrane w %.1f s." % play_time
	else:
		ui_end_text.text = "Zebrane świetliki: %d z 12. %s" % [got, "Ogniki zgasiły latarnię." if lives <= 0 else "Latarnia się wypaliła."]


func _unhandled_input(e: InputEvent) -> void:
	if e is InputEventKey and e.pressed and not e.echo:
		if (e.physical_keycode == KEY_ENTER or e.physical_keycode == KEY_SPACE) and mode == "title":
			_start()
		elif e.physical_keycode == KEY_R and mode != "title":
			_start()


func _key(k: Key) -> bool:
	return Input.is_physical_key_pressed(k)


func _physics_process(dt: float) -> void:
	if mode != "play":
		cam_yaw += dt * 0.12
		_animate(dt)
		return
	play_time += dt
	if _key(KEY_Q):
		cam_yaw += dt * 1.8
	if _key(KEY_E):
		cam_yaw -= dt * 1.8
	var ix := float(_key(KEY_D) or _key(KEY_RIGHT)) - float(_key(KEY_A) or _key(KEY_LEFT))
	var iz := float(_key(KEY_W) or _key(KEY_UP)) - float(_key(KEY_S) or _key(KEY_DOWN))
	var inp := Vector2(ix, iz).limit_length(1.0)
	var fwd := Vector3(-sin(cam_yaw), 0, -cos(cam_yaw))
	var right := Vector3(cos(cam_yaw), 0, -sin(cam_yaw))
	var p := player.position
	var wet := p.y < water_y + 0.1 and Vector2(p.x - POND.x, p.z - POND.z).length() < POND_R + 1
	var speed := (7.5 if _key(KEY_SHIFT) else 4.6) * (0.55 if wet else 1.0)
	var target := (fwd * inp.y + right * inp.x) * speed
	var acc := 14.0 if player.is_on_floor() else 4.0
	player.velocity.x = lerpf(player.velocity.x, target.x, minf(1.0, acc * dt))
	player.velocity.z = lerpf(player.velocity.z, target.z, minf(1.0, acc * dt))
	if inp.length() > 0.1:
		facing = atan2(target.x, target.z)
	var vis := player.get_node("Visual") as Node3D
	vis.rotation.y = lerp_angle(vis.rotation.y, facing, minf(1.0, 12.0 * dt))
	if player.is_on_floor():
		if _key(KEY_SPACE):
			player.velocity.y = 8.2
	else:
		player.velocity.y -= 21.0 * dt
	player.move_and_slide()
	var r := Vector2(player.position.x, player.position.z).length()
	if r > 49.0:
		player.position.x *= 49.0 / r
		player.position.z *= 49.0 / r
	lamp -= dt * 100.0 / LAMP_SECONDS
	for f in flies:
		if f.got:
			continue
		var d: Vector3 = f.node.position - player.position - Vector3(0, 0.9, 0)
		if d.length() < 1.25:
			f.got = true
			f.node.visible = false
			got += 1
			lamp = minf(100.0, lamp + 25.0)
			sparks.global_position = f.node.position
			sparks.restart()
	for w in wisps:
		var wp: Vector3 = w.node.position
		var dist := Vector2(player.position.x - wp.x, player.position.z - wp.z).length()
		if inv <= 0.0 and dist < 1.0 and absf(player.position.y + 0.9 - wp.y) < 1.4:
			lives -= 1
			inv = 2.0
			var away := Vector3(player.position.x - wp.x, 0, player.position.z - wp.z).normalized()
			player.velocity = away * 9.0 + Vector3(0, 5, 0)
	inv = maxf(0.0, inv - dt)
	vis.visible = inv <= 0.0 or int(inv * 10.0) % 2 == 0
	_animate(dt)
	_hud()
	if got >= FLIES:
		_finish(true)
	elif lamp <= 0.0 or lives <= 0:
		_finish(false)


func _animate(dt: float) -> void:
	for f in flies:
		if f.got:
			continue
		f.t += dt
		var h: Vector3 = f.home
		f.node.position = Vector3(h.x + sin(f.t * 0.9) * 0.4, h.y + sin(f.t * 1.7) * 0.25, h.z + cos(f.t * 0.7) * 0.4)
	for w in wisps:
		w.t += dt
		var wp: Vector3 = w.node.position
		var dist := Vector2(player.position.x - wp.x, player.position.z - wp.z).length()
		var chase := dist < 10.0 and mode == "play"
		var tg: Vector3 = player.position if chase else w.target
		var sp := 3.6 if chase else 2.2
		var dl := Vector2(tg.x - wp.x, tg.z - wp.z)
		if not chase and dl.length() < 1.5:
			_pick_target(w)
		if dl.length() > 0.01:
			var step := dl.normalized() * sp * dt
			wp.x += step.x
			wp.z += step.y
		wp.y = height(wp.x, wp.z) + 1.3 + sin(w.t * 2.0) * 0.25
		w.node.position = wp
		for i in 3:
			(w.motes[i] as Node3D).position = Vector3(cos(w.t * 3 + i * 2.1) * 0.7, sin(w.t * 4 + i) * 0.3, sin(w.t * 3 + i * 2.1) * 0.7)
	var lv := maxf(lamp, 0.0) / 100.0
	var now := Time.get_ticks_msec()
	lamp_light.light_energy = (0.8 + 3.2 * lv) * (0.93 + sin(now * 0.013) * 0.04 + sin(now * 0.031) * 0.03)
	(lamp_mesh.material_override as StandardMaterial3D).albedo_color = Color(1.0, 0.55 + 0.25 * lv, 0.25 * lv)
	_camera(dt)


func _camera(dt: float) -> void:
	var p := player.position
	var aspect := float(get_viewport().get_visible_rect().size.x) / maxf(1.0, get_viewport().get_visible_rect().size.y)
	var dist := 12.0 if aspect < 1.0 else 9.0
	var ht := 5.6 if aspect < 1.0 else 4.6
	var sx := sin(cam_yaw)
	var sz := cos(cam_yaw)
	var dd := dist
	for q in posts:
		if q.crown <= 0.0:
			continue
		var qx: float = q.x - p.x
		var qz: float = q.z - p.z
		var t := qx * sx + qz * sz
		if t < 0.8 or t > dd + q.crown:
			continue
		if absf(qx * sz - qz * sx) < q.crown + 0.3:
			dd = maxf(2.2, t - q.crown - 0.4)
	var want := Vector3(p.x + sx * dd, p.y + ht * (0.45 + 0.55 * dd / dist), p.z + sz * dd)
	want.y = maxf(want.y, height(want.x, want.z) + 1.2)
	for q in posts:
		if q.crown > 0.0 and Vector2(want.x - q.x, want.z - q.z).length() < q.crown + 0.4 and want.y < q.top - 1.0:
			want.y = q.top - 0.5
	cam.position = cam.position.lerp(want, 1.0 - exp(-dt * 6.0))
	cam.look_at(p + Vector3(0, 1.2, 0), Vector3.UP)

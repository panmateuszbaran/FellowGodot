extends "res://proto/game.gd"
## Świetliki: collect twelve fireflies in a night valley before the lantern goes out; avoid the wisps.
## Everything is built here from code with FellowEngine's prototyping kit (res://proto/, milestone 342: the title, end
## and pause screens, restart, the character, its camera and the HUD come from it). Written by hand before the kit (the
## Three.js comparison's version, commit f76c22e05f): 914 lines.

const P = preload("res://proto/proto.gd")
const POND := Vector3(6, 0, -4)
const POND_R := 11.0
const FLIES := 12
const LAMP_SECONDS := 75.0

var rng := RandomNumberGenerator.new()
var water_y := 0.0
var pads: Array[Rect2] = [] # the platforms and their steps, grown by 3 m: no props on them
var posts: Array = [] # posts, trees, big rocks: props keep 3 m from them
var spots: Array = [] # fireflies' places on the platforms and the low post

var flies := P.Group.new() # each {node, home, taken, t}
var wisps: Array = [] # each {node, motes, target, t}
var sparks: GPUParticles3D
var lamp_light: OmniLight3D
var lamp_mat: StandardMaterial3D

var got := 0
var lives := 3
var lamp := 100.0
var count_label: Label
var hearts_label: Label
var lamp_bar: ProgressBar


static func smooth(a: float, b: float, x: float) -> float:
	var t := clampf((x - a) / (b - a), 0.0, 1.0)
	return t * t * (3.0 - 2.0 * t)


static func height(x: float, z: float) -> float:
	var r := Vector2(x, z).length()
	var h := sin(x * 0.08) * 1.6 + cos(z * 0.07) * 1.4 + sin((x + z) * 0.13) * 0.6 + cos(x * 0.21 - z * 0.17) * 0.35
	h -= (1.0 - smooth(0.0, POND_R, Vector2(x - POND.x, z - POND.z).length())) * 2.8
	h += smooth(40.0, 57.0, r) * 14.0
	return h


func _setup() -> void:
	title = "Świetliki"
	subtitle = "Zbierz dwanaście świetlików, zanim zgaśnie latarnia.\nOmijaj fioletowe błędne ogniki."
	controls = "WASD / strzałki: ruch    Spacja: skok    Shift: bieg    Q / E: kamera"
	start_text = "Zacznij (Enter)"
	again_text = "Jeszcze raz (R)"
	pause_text = "Pauza"
	resume_text = "Graj dalej (Esc)"
	rng.seed = 20261207
	water_y = height(POND.x, POND.z) + 0.75
	P.environment(self, "night")
	P.terrain(self, height, 140, _ground_color)
	P.water(self, Vector3(POND.x, water_y, POND.z), POND_R + 1.5)
	_props()
	_player()
	_fireflies()
	_wisps()
	var h := P.hud(ui)
	hud = h
	count_label = P.label(h.left, "")
	hearts_label = P.label(h.left, "", 0, Color(1.0, 0.42, 0.54))
	P.label(h.right, "Latarnia", 13, Color(0.6, 0.65, 0.78)).horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	lamp_bar = P.bar(h.right, Color(1.0, 0.68, 0.26))


func _ground_color(x: float, z: float, _y: float) -> Color:
	var c := Color(0.09 + 0.05 * sin(x * 0.3 + z * 0.2), 0.19 + 0.04 * sin(z * 0.27), 0.12)
	c = c.lerp(Color(0.2, 0.21, 0.25), smooth(42.0, 54.0, Vector2(x, z).length()))
	c = c.lerp(Color(0.11, 0.12, 0.1), (1.0 - smooth(POND_R - 1.0, POND_R + 2.0, Vector2(x - POND.x, z - POND.z).length())) * 0.8)
	return c.linear_to_srgb() # chosen as linear values (the version before the kit)


# ---------- world ----------
func _clear(x: float, z: float) -> bool:
	var r := Vector2(x, z).length()
	if P.flat_distance(Vector3(x, 0, z), POND) < POND_R + 2 or r < 7 or r > 46:
		return false
	for pad in pads:
		if pad.has_point(Vector2(x, z)):
			return false
	return P.spaced(posts, Vector3(x, 0, z), 3.0)


func _platform(cx: float, cz: float, s: float, h: float, dir: Vector2, stone: Material) -> void:
	var top := height(cx, cz) + h
	var bottom := minf(minf(height(cx - s / 2, cz - s / 2), height(cx + s / 2, cz + s / 2)), height(cx, cz)) - 1.5
	P.box(self, Vector3(cx, (top + bottom) / 2, cz), Vector3(s, top - bottom, s), stone)
	pads.append(Rect2(cx - s / 2, cz - s / 2, s, s).grow(3.0))
	var steps := ceili(h / 1.1)
	for i in range(1, steps + 1):
		var d := s / 2 + i * 1.3 - 0.4
		var x := cx + dir.x * d
		var z := cz + dir.y * d
		var t := top - i * (h / (steps + 1)) - 0.05
		var b := height(x, z) - 1.5
		var size := Vector3(1.4 if dir.x != 0 else 2.4, t - b, 1.4 if dir.y != 0 else 2.4)
		P.box(self, Vector3(x, (t + b) / 2, z), size, stone)
		pads.append(Rect2(x - size.x / 2, z - size.z / 2, size.x, size.z).grow(3.0))
	for i in 4:
		var a := i * PI / 2 + 0.6
		P.cylinder(self, Vector3(cx + cos(a) * s * 0.42, top, cz + sin(a) * s * 0.42), 0.26, 0.9 + (i % 2) * 0.5, stone, false, 0.22, 7)
	spots.append(Vector3(cx, top + 1.1, cz))


func _props() -> void:
	var stone := P.mat(Color(0.42, 0.44, 0.49))
	_platform(-18, 12, 6, 2.6, Vector2(1, 0), stone)
	_platform(21, 17, 5, 3.0, Vector2(0, -1), stone)
	_platform(-9, -25, 6, 2.2, Vector2(0, 1), stone)
	for p in [[-26, -6, 3.6], [14, -22, 2.8], [28, -4, 4.2], [-4, 26, 3.2], [-30, 22, 2.6], [9, 9, 1.25]]:
		var g := height(p[0], p[1])
		P.cylinder(self, Vector3(p[0], g - 0.75, p[1]), 0.75, p[2] + 1.5, stone, true, 0.62, 9)
		posts.append(Vector3(p[0], 0, p[1]))
		if p[2] < 1.4:
			spots.append(Vector3(p[0], g + p[2] + 1.0, p[1]))
	# trees: a trunk and three cones of crown, instanced; the trunk solid, the crown in the camera's way
	var trees := P.sample(64, func():
		var x := rng.randf() * 100 - 50
		var z := rng.randf() * 100 - 50
		if not _clear(x, z):
			return null
		var s := 0.8 + rng.randf() * 0.7
		posts.append(Vector3(x, 0, z))
		return Transform3D(Basis(Vector3.UP, rng.randf() * TAU).scaled(Vector3.ONE * s), Vector3(x, height(x, z) + s, z))
	, 40)
	var crowns := []
	for t: Transform3D in trees:
		var s := t.basis.get_scale().y
		for j in 3:
			var k := (1.15 - j * 0.28) * s
			crowns.append(Transform3D(Basis(Vector3.UP, rng.randf() * TAU).scaled(Vector3.ONE * k), t.origin + Vector3(0, s * (1.0 + j * 1.25), 0)))
	P.multimesh(self, P.cylinder_mesh(0.32, 2.0, 0.22, 6), P.mat(Color(0.23, 0.16, 0.12), 1.0), trees)
	P.multimesh(self, P.cylinder_mesh(1.6, 2.6, 0.0, 7), P.mat(Color(0.09, 0.22, 0.15), 0.9, {"flat": true}), crowns)
	P.solids(self, trees, {"cylinder": [0.38, 3.0], "y": 0.5})
	P.solids(self, trees, {"cylinder": [1.7, 4.5], "y": 2.5, "layer": P.LAYER_CAMERA})
	# rocks; the big ones solid
	var big := []
	var rocks := P.sample(26, func():
		var x := rng.randf() * 96 - 48
		var z := rng.randf() * 96 - 48
		if not _clear(x, z):
			return null
		var s := 0.4 + rng.randf() * 0.9
		if s > 0.8:
			big.append(Transform3D(Basis.from_scale(Vector3.ONE * s), Vector3(x, height(x, z), z)))
			posts.append(Vector3(x, 0, z))
		return Transform3D(Basis.from_euler(Vector3(rng.randf(), rng.randf() * 6, rng.randf())).scaled(Vector3(s * 2.6, s * 2, s * 2)), Vector3(x, height(x, z) + s * 0.3, z))
	, 80)
	P.multimesh(self, P.sphere_mesh(0.5, 6, 3), P.mat(Color(0.35, 0.36, 0.4), 0.95, {"flat": true}), rocks)
	P.solids(self, big, {"sphere": 1.05})
	# grass
	var grass := []
	for i in 2200:
		var x := rng.randf() * 92 - 46
		var z := rng.randf() * 92 - 46
		var s := 0.6 + rng.randf()
		var tilt := Vector3(rng.randf() * 0.4 - 0.2, 0, rng.randf() * 0.4 - 0.2)
		if P.flat_distance(Vector3(x, 0, z), POND) > POND_R and Vector2(x, z).length() < 44:
			grass.append(Transform3D(Basis.from_euler(tilt).scaled(Vector3.ONE * s), Vector3(x, height(x, z) + 0.2, z)))
	P.multimesh(self, P.cylinder_mesh(0.05, 0.5, 0.0, 3, 0), P.mat(Color(0.17, 0.35, 0.2), 1.0), grass, false)


# ---------- the player and its lantern ----------
func _player() -> void:
	var pl := P.Character.new()
	var fig := P.figure(pl.visual, Color(0.18, 0.36, 0.56))
	lamp_mat = P.mat(Color(1.0, 0.77, 0.42), 1.0, {"unshaded": true})
	var lamp_mesh := P.sphere(pl.visual, Vector3(0.42, 0.75, 0.15), 0.11, lamp_mat, false)
	var halo := P.glow(pl.visual, Color(1.0, 0.8, 0.45), 1.4, 0.9, lamp_mesh.position)
	for m in fig.get_children() + [lamp_mesh, halo]:
		m.layers = 2 # the player's own meshes cast the moon's shadow, not the lantern's (its caster mask: 1)
	lamp_light = P.omni(pl.visual, Vector3(0.42, 0.9, 0.15), Color(1.0, 0.65, 0.3), 1.0, 13.0, true)
	lamp_light.omni_attenuation = 1.0
	lamp_light.shadow_caster_mask = 1
	add_child(pl)
	var cam := P.FollowCamera.new()
	cam.target = pl
	add_child(cam)
	pl.camera = cam
	player = pl
	camera = cam


# ---------- fireflies, wisps ----------
func _fireflies() -> void:
	var more := P.sample(FLIES - spots.size(), func(so_far: Array):
		var x := rng.randf() * 80 - 40
		var z := rng.randf() * 80 - 40
		var p := Vector3(x, height(x, z) + 1.3, z)
		return p if _clear(x, z) and P.spaced(spots + so_far, p, 11.0) else null
	, 250)
	var core := P.mat(Color(1.0, 0.95, 0.66), 1.0, {"unshaded": true})
	for p in spots + more:
		var n := Node3D.new()
		n.position = p
		add_child(n)
		P.sphere(n, Vector3.ZERO, 0.13, core, false, 8)
		P.glow(n, Color(1.0, 0.82, 0.35), 2.2)
		P.glow(n, Color(1.0, 0.95, 0.75), 0.7, 1.5)
		P.omni(n, Vector3.ZERO, Color(1.0, 0.85, 0.4), 0.8, 3.5)
		flies.add(n, {"t": rng.randf() * 6.0})
	sparks = P.burst(self, Color(1.0, 0.85, 0.4))


func _wisps() -> void:
	var dark := P.mat(Color(0.16, 0.06, 0.32), 1.0, {"unshaded": true})
	for i in 3:
		var n := Node3D.new()
		add_child(n)
		P.sphere(n, Vector3.ZERO, 0.32, dark, false)
		P.glow(n, Color(0.55, 0.35, 1.0), 3.4, 0.9)
		P.omni(n, Vector3.ZERO, Color(0.55, 0.35, 1.0), 1.2, 5.0)
		var motes := []
		for j in 3:
			motes.append(P.glow(n, Color(0.75, 0.6, 1.0), 0.6, 1.2))
		wisps.append({"node": n, "motes": motes, "target": Vector3.ZERO, "t": rng.randf() * 9.0})


func _pick_target(w: Dictionary) -> void:
	var a := rng.randf() * TAU
	var r := 8.0 + rng.randf() * 30.0
	w.target = Vector3(cos(a) * r, 0, sin(a) * r)


# ---------- rules ----------
func _reset() -> void:
	got = 0
	lives = 3
	lamp = 100.0
	camera.yaw = 0.6
	player.place(Vector3(-2, height(-2, 6) + 0.05, 6))
	flies.reset()
	for i in wisps.size():
		var a := i * 2.1 + 1.0
		var x := cos(a) * 28
		var z := sin(a) * 28
		wisps[i].node.position = Vector3(x, height(x, z) + 1.3, z)
		_pick_target(wisps[i])
	_update_hud()


func _play(dt: float) -> void:
	var p: Vector3 = player.position
	player.speed_scale = 0.55 if p.y < water_y + 0.1 and P.flat_distance(p, POND) < POND_R + 1 else 1.0
	var r := Vector2(p.x, p.z).length()
	if r > 49.0:
		player.position = Vector3(p.x * 49.0 / r, p.y, p.z * 49.0 / r)
	lamp -= dt * 100.0 / LAMP_SECONDS
	for f in flies.touch(p + Vector3(0, 0.9, 0), 1.25):
		got += 1
		lamp = minf(100.0, lamp + 25.0)
		P.burst_at(sparks, f.node.position)
	for w in wisps:
		var wp: Vector3 = w.node.position
		if P.flat_distance(p, wp) < 1.0 and absf(p.y + 0.9 - wp.y) < 1.4 and player.hit(wp):
			lives -= 1
	_animate(dt)
	_update_hud()
	if got >= FLIES:
		finish(true, "Dolina rozświetlona!", "Wszystkie świetliki zebrane w %.1f s." % play_time)
	elif lamp <= 0.0 or lives <= 0:
		finish(false, "Ciemność…", "Zebrane świetliki: %d z 12. %s" % [got, "Ogniki zgasiły latarnię." if lives <= 0 else "Latarnia się wypaliła."], Color(0.73, 0.65, 1.0))


func _idle(dt: float) -> void:
	_animate(dt)


func _update_hud() -> void:
	count_label.text = "Świetliki %d / 12" % got
	hearts_label.text = P.hearts(lives, 3)
	lamp_bar.value = maxf(lamp, 0.0)


func _animate(dt: float) -> void:
	for f in flies.active():
		f.t += dt
		f.node.position = f.home + Vector3(sin(f.t * 0.9) * 0.4, sin(f.t * 1.7) * 0.25, cos(f.t * 0.7) * 0.4)
	var p: Vector3 = player.position
	for w in wisps:
		w.t += dt
		var wp: Vector3 = w.node.position
		var chase: bool = mode == "play" and P.flat_distance(p, wp) < 10.0
		var tg: Vector3 = p if chase else w.target
		var step := Vector2(tg.x - wp.x, tg.z - wp.z)
		if not chase and step.length() < 1.5:
			_pick_target(w)
		if step.length() > 0.01:
			step = step.normalized() * (3.6 if chase else 2.2) * dt
			wp += Vector3(step.x, 0, step.y)
		wp.y = height(wp.x, wp.z) + 1.3 + sin(w.t * 2.0) * 0.25
		w.node.position = wp
		for i in 3:
			w.motes[i].position = Vector3(cos(w.t * 3 + i * 2.1) * 0.7, sin(w.t * 4 + i) * 0.3, sin(w.t * 3 + i * 2.1) * 0.7)
	var lv := maxf(lamp, 0.0) / 100.0
	var now := Time.get_ticks_msec()
	lamp_light.light_energy = (0.8 + 3.2 * lv) * (0.93 + sin(now * 0.013) * 0.04 + sin(now * 0.031) * 0.03)
	lamp_mat.albedo_color = Color(1.0, 0.55 + 0.25 * lv, 0.25 * lv)

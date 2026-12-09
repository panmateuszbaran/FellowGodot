extends "res://proto/game.gd"
## The prototyping kit's second example (milestone 345): ten coins in a walled arena, four guards that wander and chase
## what they see (round the walls: milestone 346's navigation mesh), three hearts. V switches the view: from above, from
## behind, through the eyes. Milestone 347: sounds made from code, crates to push, a dais to step up on.

const P = preload("res://proto/proto.gd")
const CRATES := [Vector3(4.0, 0.5, -3.0), Vector3(5.1, 0.5, -3.0), Vector3(4.55, 1.5, -3.0)] # a pile to push

var rng := RandomNumberGenerator.new()
var coins := P.Group.new()
var guards: Array = []
var views: Array = []
var view := 0
var hearts := 3
var sparks: GPUParticles3D
var info: Label
var life: Label
var sfx := {}
var blips := 0 # the view switches' sounds played (for a play step: `playing` ends with the sound)
var crates: Array = []


func _setup() -> void:
	title = "Arena"
	subtitle = "Ten coins in the arena. The guards chase whoever they see."
	controls = "WASD: move    Space: jump    Shift: run    Q / E: turn    V: view    mouse: look (eyes)"
	rng.seed = 11
	P.input({"view": ["V", "joy:y"]})
	P.environment(self, "day")
	var stone := P.mat(Color(0.56, 0.52, 0.47), 0.9)
	P.box(self, Vector3(0, -0.5, 0), Vector3(46, 1, 46), P.mat(Color(0.36, 0.47, 0.27)))
	for i in 4:
		var side := Vector3(sin(i * PI / 2), 0, cos(i * PI / 2))
		P.box(self, side * 22.5 + Vector3(0, 1.25, 0), Vector3(46, 2.5, 1) if i % 2 == 0 else Vector3(1, 2.5, 46), stone)
	P.box(self, Vector3(0, 1.25, 9), Vector3(12, 2.5, 1), stone) # a wall to go round
	P.box(self, Vector3(-6, 0.125, -8), Vector3(6, 0.25, 6), P.mat(Color(0.62, 0.58, 0.5), 0.9)) # a dais, one step up
	for at in CRATES:
		crates.append(P.crate(self, at, Vector3.ONE, 12.0))
	var clear := func(p: Vector3) -> bool:
		return (absf(p.x) > 8.5 or absf(p.z - 9.0) > 3.0) and (absf(p.x + 6.0) > 4.5 or absf(p.z + 8.0) > 4.5) and (absf(p.x - 4.6) > 2.5 or absf(p.z + 3.0) > 2.5)
	var pillars := P.sample(14, func(so_far: Array):
		var p := Vector3(rng.randf_range(-18, 18), 0, rng.randf_range(-18, 18))
		return p if p.length() > 7.0 and clear.call(p) and P.spaced(so_far, p, 6.0) else null # an open square in the middle
	)
	for p in pillars:
		P.box(self, p + Vector3(0, 1.5, 0), Vector3(1.8, 3, 1.8), stone)
	var gold := P.mat(Color(1.0, 0.78, 0.25), 0.35, {"emission": Color(1.0, 0.65, 0.15), "emission_energy": 1.2})
	var places := P.sample(10, func(so_far: Array):
		var p := Vector3(rng.randf_range(-19, 19), 0, rng.randf_range(-19, 19))
		return p if clear.call(p) and P.spaced(so_far, p, 6.0) and P.spaced(pillars, p, 2.5) else null
	)
	for p in places:
		var c := P.cylinder(self, p + Vector3(0, 0.86, 0), 0.4, 0.08, gold, false, -1.0, 20)
		c.rotation.x = PI / 2
		P.glow(c, Color(1.0, 0.85, 0.4), 1.3)
		coins.add(c)
	P.navigation(self) # the guards' way round the walls
	sparks = P.burst(self, Color(1.0, 0.85, 0.35))
	for n in ["coin", "hit", "jump", "blip", "win", "lose"]:
		sfx[n] = P.sound(self, n, -4.0)
	var pl := P.Character.new()
	P.figure(pl.visual, Color(0.25, 0.45, 0.8))
	add_child(pl)
	pl.jumped.connect(sfx.jump.play)
	player = pl
	var red := P.mat(Color(0.75, 0.16, 0.12), 0.6, {"flat": true})
	for i in 4:
		var g := P.Enemy.new()
		P.sphere(g.visual, Vector3(0, 0.75, 0), 0.65, red, false, 7)
		P.glow(g.visual, Color(1.0, 0.9, 0.3), 0.35, 2.0, Vector3(0, 0.95, 0.55))
		add_child(g)
		g.spotted.connect(P.sound(self, "alarm", -2.0, g).play)
		g.rng.seed = i
		g.place(Vector3(sin(i * PI / 2 + 0.8), 0, cos(i * PI / 2 + 0.8)) * 14.0)
		g.target = pl
		guards.append(g)
	var above := P.FollowCamera.new().top_down()
	var behind := P.FollowCamera.new()
	var eyes := P.FirstPersonCamera.new()
	for c in [above, behind, eyes]:
		c.target = pl
		add_child(c)
		views.append(c)
	use_camera(above)
	var h := P.hud(ui)
	hud = h
	info = P.label(h.left, "")
	life = P.label(h.right, "", 26, Color(1.0, 0.4, 0.4))


func _reset() -> void:
	coins.reset()
	hearts = 3
	for k in crates.size():
		var c: RigidBody3D = crates[k]
		c.global_transform = Transform3D(Basis(), CRATES[k])
		c.linear_velocity = Vector3.ZERO
		c.angular_velocity = Vector3.ZERO
	player.place(Vector3(0, 0.1, 0))
	for g in guards:
		g.place(g.home)


func _unhandled_input(e: InputEvent) -> void:
	super(e)
	if mode == "play" and e.is_action_pressed("view") and not e.is_echo():
		view = (view + 1) % views.size()
		use_camera(views[view])
		sfx.blip.play()
		blips += 1


func _play(dt: float) -> void:
	for c in coins.touch(player.position + Vector3(0, 0.9, 0), 1.1):
		P.burst_at(sparks, c.node.position)
		sfx.coin.play()
	for g in guards:
		if g.touches(player) and player.hit(g.global_position):
			hearts -= 1
			sfx.hit.play()
	info.text = "Coins %d / %d" % [coins.taken(), coins.items.size()]
	life.text = P.hearts(hearts, 3)
	if coins.left() == 0:
		finish(true, "All the coins!", "In %.1f s." % play_time)
		sfx.win.play()
	elif hearts <= 0:
		finish(false, "Caught", "%d of %d coins." % [coins.taken(), coins.items.size()], Color(1.0, 0.55, 0.45))
		sfx.lose.play()
	_idle(dt)


func _idle(dt: float) -> void:
	for c in coins.active():
		c.node.rotate_y(dt * 2.5)

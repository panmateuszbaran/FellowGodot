extends "res://proto/game.gd"
## The prototyping kit's fourth example (milestone 355): eight coins in a market square full of people, boulders rolling
## down a ramp across it. With FellowEngine's bodies the crowd is shoved aside as you go (decision 0510) and a boulder
## knocks whoever it meets, you or them (decision 0509); a boulder that knocks you hard costs a heart (its pushed
## signal, decision 0514).

const P = preload("res://proto/proto.gd")
const BOULDER_EVERY := 3.5 ## seconds between boulders
const BOULDER_LIFE := 11.0 ## seconds a boulder rolls before it is taken away
const RAMP_TOP := Vector3(0, 5.2, -17.5)

var rng := RandomNumberGenerator.new()
var coins := P.Group.new()
var crowd: Array = []
var boulders: Array = [] ## [body, seconds left] — parked under the square when not rolling
var boulder_clock := 1.5
var hearts := 3
var sparks: GPUParticles3D
var info: Label
var life: Label
var sfx := {}


func _setup() -> void:
	title = "Square"
	subtitle = "Eight coins in a crowded market. Mind the boulders."
	controls = "WASD: move    Space: jump    Shift: run"
	rng.seed = 5
	P.environment(self, "day")
	var stone := P.mat(Color(0.62, 0.57, 0.5), 0.9)
	var wall := P.mat(Color(0.78, 0.7, 0.58), 0.95)
	P.box(self, Vector3(0, -0.5, 0), Vector3(40, 1, 40), P.mat(Color(0.55, 0.5, 0.44), 0.95)) # the square's stones
	for i in 4: # houses round it, a gap in the north for the ramp
		var side := Vector3(sin(i * PI / 2), 0, cos(i * PI / 2))
		if i == 2:
			P.box(self, Vector3(-11.5, 1.75, -19), Vector3(17, 3.5, 2), wall)
			P.box(self, Vector3(11.5, 1.75, -19), Vector3(17, 3.5, 2), wall)
		else:
			P.box(self, side * 19 + Vector3(0, 1.75, 0), Vector3(40, 3.5, 2) if i % 2 == 0 else Vector3(2, 3.5, 40), wall)
	var ramp := P.box(self, Vector3(0, 2.2, -14.0), Vector3(6, 0.4, 9.6), stone) # down into the square from the north
	ramp.rotation.x = 0.5 # its north end up at 4.5 m, its south end on the square
	P.box(self, Vector3(-3.2, 2.5, -14.0), Vector3(0.4, 5, 9), wall) # its sides
	P.box(self, Vector3(3.2, 2.5, -14.0), Vector3(0.4, 5, 9), wall)
	var stalls := [Vector3(-8, 0, -2), Vector3(8, 0, -2), Vector3(-8, 0, 8), Vector3(8, 0, 8), Vector3(0, 0, 11)]
	for s in stalls: # market stalls to go round
		P.box(self, s + Vector3(0, 0.5, 0), Vector3(3, 1, 1.6), P.mat(Color(0.55, 0.38, 0.22), 0.85))
		P.box(self, s + Vector3(0, 2.2, 0), Vector3(3.4, 0.15, 2.2), P.mat(Color(0.8, 0.25, 0.2), 0.8))
	var gold := P.mat(Color(1.0, 0.78, 0.25), 0.35, {"emission": Color(1.0, 0.65, 0.15), "emission_energy": 1.2})
	var places := P.sample(8, func(so_far: Array):
		var p := Vector3(rng.randf_range(-15, 15), 0, rng.randf_range(-8, 15))
		return p if P.spaced(so_far, p, 5.0) and P.spaced(stalls, p, 2.8) and p.length() > 3.0 else null
	)
	for p in places:
		var c := P.cylinder(self, p + Vector3(0, 0.86, 0), 0.4, 0.08, gold, false, -1.0, 20)
		c.rotation.x = PI / 2
		P.glow(c, Color(1.0, 0.85, 0.4), 1.3)
		coins.add(c)
	P.navigation(self) # the crowd's way round the stalls
	sparks = P.burst(self, Color(1.0, 0.85, 0.35))
	for n in ["coin", "hit", "jump", "win", "lose"]:
		sfx[n] = P.sound(self, n, -4.0)
	sfx["rumble"] = P.sound(self, {"wave": "noise", "freq": 60.0, "seconds": 0.6, "attack": 0.05, "release": 0.4}, -8.0)
	var colors := [Color(0.7, 0.35, 0.2), Color(0.3, 0.5, 0.3), Color(0.55, 0.45, 0.7), Color(0.8, 0.7, 0.3), Color(0.35, 0.45, 0.6)]
	for i in 18: # the crowd: passers-by (no target, no sight) wandering round the square
		var v := P.Enemy.new(0.3, 1.75)
		v.sight = 0.0
		v.speed = rng.randf_range(0.8, 1.4)
		v.wander_radius = 5.0
		v.rest = Vector2(0.5, 3.0)
		v.avoidance = true # passers-by step aside from each other and from the player (milestone 356)
		P.figure(v.visual, colors[i % colors.size()], Color(0.9, 0.75, 0.6), i % 3 == 0, rng.randf_range(1.6, 1.85))
		add_child(v)
		v.rng.seed = 100 + i
		crowd.append(v)
	for i in 3:
		boulders.append([P.ball(self, Vector3(i * 3.0, -20, 0), 0.75, 300.0), 0.0])
	var pl := P.Character.new()
	P.figure(pl.visual, Color(0.25, 0.45, 0.8))
	pl.avoided = true
	add_child(pl)
	pl.jumped.connect(sfx.jump.play)
	if pl.has_signal("pushed"): # FellowEngine's body tells what knocked it and how hard (decision 0514)
		pl.pushed.connect(_knocked)
	player = pl
	var cam := P.FollowCamera.new()
	cam.target = pl
	add_child(cam)
	pl.camera = cam
	camera = cam
	var h := P.hud(ui)
	hud = h
	info = P.label(h.left, "")
	life = P.label(h.right, "", 26, Color(1.0, 0.4, 0.4))


func _reset() -> void:
	coins.reset()
	hearts = 3
	boulder_clock = 1.5
	for b in boulders:
		_park(b)
	for i in crowd.size():
		var a := i * 2.4
		crowd[i].place(Vector3(sin(a) * (4.0 + i * 0.55), 0.05, 3.0 + cos(a) * (4.0 + i * 0.45)))
	player.place(Vector3(0, 0.1, 9))


func _park(b: Array) -> void:
	var body: RigidBody3D = b[0]
	body.global_position = Vector3(boulders.find(b) * 3.0, -20, 0)
	body.linear_velocity = Vector3.ZERO
	body.angular_velocity = Vector3.ZERO
	body.freeze = true
	b[1] = 0.0


## Sends a boulder down the ramp (or from `at` with `velocity`); the one rolling longest if all are.
func roll(at := Vector3.INF, velocity := Vector3.INF) -> RigidBody3D:
	var b: Array = boulders[0]
	for x in boulders:
		if x[1] <= 0.0:
			b = x
			break
		if x[1] < b[1]:
			b = x
	var body: RigidBody3D = b[0]
	body.freeze = false
	body.global_position = at if at != Vector3.INF else RAMP_TOP + Vector3(rng.randf_range(-1.8, 1.8), 0, 0)
	body.linear_velocity = velocity if velocity != Vector3.INF else Vector3(rng.randf_range(-0.6, 0.6), 0, 2.0)
	body.angular_velocity = Vector3.ZERO
	b[1] = BOULDER_LIFE
	sfx.rumble.play()
	return body


func _play(dt: float) -> void:
	boulder_clock -= dt
	if boulder_clock <= 0.0:
		boulder_clock = BOULDER_EVERY
		roll()
	var chest: Vector3 = player.global_position + Vector3(0, 0.9, 0)
	for b in boulders:
		if b[1] <= 0.0:
			continue
		var body: RigidBody3D = b[0]
		b[1] -= dt
		if b[1] <= 0.0 or body.global_position.y < -5.0:
			_park(b)
			continue
		# Without FellowEngine's pushed signal: caught by a rolling one near the player's chest.
		if not player.has_signal("pushed") and body.linear_velocity.length() > 2.0 and body.global_position.distance_to(chest) < 1.35 and player.hit(body.global_position, 0.0, 0.0):
			hearts -= 1
			sfx.hit.play()
	for c in coins.touch(chest, 1.1):
		P.burst_at(sparks, c.node.position)
		sfx.coin.play()
	info.text = "Coins %d / %d" % [coins.taken(), coins.items.size()]
	life.text = P.hearts(hearts, 3)
	if coins.left() == 0:
		finish(true, "All the coins!", "In %.1f s." % play_time)
		sfx.win.play()
	elif hearts <= 0:
		finish(false, "Flattened", "%d of %d coins." % [coins.taken(), coins.items.size()], Color(1.0, 0.55, 0.45))
		sfx.lose.play()
	_idle(dt)


## A boulder that knocked the player hard (more than 80 kg m/s: a walk's worth for its 70 kg) costs a heart; the knock
## is the boulder's own.
func _knocked(by: Node3D, impulse: Vector3, _at: Vector3) -> void:
	if mode == "play" and by is RigidBody3D and impulse.length() > 80.0 and player.hit(by.global_position, 0.0, 0.0):
		hearts -= 1
		sfx.hit.play()


func _idle(dt: float) -> void:
	for c in coins.active():
		c.node.rotate_y(dt * 2.5)

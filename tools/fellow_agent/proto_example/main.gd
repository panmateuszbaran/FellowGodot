extends "res://proto/game.gd"
## The prototyping kit's example (milestone 342): eight gems on a hilly meadow, a minute to collect them; the grass parts
## round the player (milestone 358). The title, end and pause screens, restart, the walking and jumping, the camera and
## the HUD's look come from the kit.

const P = preload("res://proto/proto.gd")
const SECONDS := 60.0

var rng := RandomNumberGenerator.new()
var gems := P.Group.new()
var time_left := SECONDS
var sparks: GPUParticles3D
var info: Label
var clock: ProgressBar


static func ground(x: float, z: float) -> float:
	return sin(x * 0.15) * 1.5 + cos(z * 0.12) * 1.8


func _setup() -> void:
	title = "Gems"
	subtitle = "Collect the eight gems before the time runs out."
	rng.seed = 7
	P.environment(self, "day")
	P.terrain(self, ground, 60, func(_x, _z, y): return Color(0.25, 0.45, 0.2).lerp(Color(0.55, 0.5, 0.35), clampf(y / 3.0, 0.0, 1.0)))
	var rocks := P.sample(30, func():
		var x := rng.randf_range(-27, 27)
		var z := rng.randf_range(-27, 27)
		return Transform3D(Basis.from_scale(Vector3.ONE * rng.randf_range(0.6, 1.4)), Vector3(x, ground(x, z), z)) if Vector2(x, z).length() > 4.0 else null
	)
	P.multimesh(self, P.sphere_mesh(0.6, 7, 4), P.mat(Color(0.45, 0.44, 0.42), 0.9, {"flat": true}), rocks)
	P.solids(self, rocks, {"sphere": 0.6})
	var places := P.sample(8, func(so_far: Array):
		var x := rng.randf_range(-24, 24)
		var z := rng.randf_range(-24, 24)
		var p := Vector3(x, ground(x, z) + 1.0, z)
		return p if P.spaced(so_far, p, 8.0) and P.spaced(rocks, p, 2.0) else null
	)
	var gem := P.mat(Color(0.3, 0.8, 1.0), 0.2, {"emission": Color(0.2, 0.6, 1.0), "emission_energy": 2.0})
	for p in places:
		var g := P.sphere(self, p, 0.35, gem, false, 6)
		P.glow(g, Color(0.4, 0.8, 1.0), 1.6)
		gems.add(g)
	P.grass(self, P.sample(12000, func():
		var x := rng.randf_range(-29, 29)
		var z := rng.randf_range(-29, 29)
		return Transform3D(Basis(Vector3.UP, rng.randf() * TAU).scaled(Vector3.ONE * rng.randf_range(0.7, 1.2)), Vector3(x, ground(x, z), z)) if ground(x, z) < 2.4 and P.spaced(rocks, Vector3(x, 0, z), 0.8) else null
	))
	sparks = P.burst(self, Color(0.5, 0.9, 1.0))
	var pl := P.Character.new()
	P.figure(pl.visual, Color(0.8, 0.3, 0.25))
	add_child(pl)
	var cam := P.FollowCamera.new()
	cam.target = pl
	add_child(cam)
	pl.camera = cam
	player = pl
	camera = cam
	var h := P.hud(ui)
	hud = h
	info = P.label(h.left, "")
	clock = P.bar(h.right, Color(0.4, 0.8, 1.0))


func _reset() -> void:
	time_left = SECONDS
	gems.reset()
	player.place(Vector3(0, ground(0, 0) + 0.1, 0))


func _play(dt: float) -> void:
	time_left -= dt
	for g in gems.touch(player.position + Vector3(0, 0.9, 0), 1.2):
		P.burst_at(sparks, g.node.position)
	info.text = "Gems %d / %d" % [gems.taken(), gems.items.size()]
	clock.value = time_left / SECONDS * 100.0
	if gems.left() == 0:
		finish(true, "All the gems!", "In %.1f s." % play_time)
	elif time_left <= 0.0:
		finish(false, "Time's up", "%d of %d." % [gems.taken(), gems.items.size()], Color(1.0, 0.55, 0.45))
	_idle(dt)


func _idle(dt: float) -> void:
	for g in gems.active():
		g.node.rotate_y(dt * 2.0)

extends "res://proto/game.gd"
## The prototyping kit's weather and fire example (milestone 387): five beacons on the hilltops at dusk, a drizzle that
## builds into a storm (the rain harder, the wind stronger, lightning at the end) over two and a half minutes. Walk to
## each beacon and press F to light it (P.fire()); all five lit before the storm breaks wins. The grass parts round the
## player. The weather and the fires are FellowEngine's: Forward+ and Mobile draw both, Compatibility the rain alone.

const P = preload("res://proto/proto.gd")
const STORM_SECONDS := 150.0
const REACH := 2.6 # metres from a beacon's foot to light it

var rng := RandomNumberGenerator.new()
var beacons: Array[Dictionary] = [] # {"node": the cairn, "top": where the fire stands, "fire": FellowGasVolume3D or null}
var weather: Node3D
var lightning: Node3D
var storm_time := 0.0
var sparks: GPUParticles3D
var info: Label
var hint: Label
var storm_bar: ProgressBar


static func ground(x: float, z: float) -> float:
	return sin(x * 0.09) * 3.0 + cos(z * 0.08 + 0.6) * 3.2 + sin((x + z) * 0.05) * 1.5


func _setup() -> void:
	title = "Beacons"
	subtitle = "Light the five beacons on the hills before the storm breaks."
	controls = "WASD / arrows: move    Space: jump    Shift: run    F: light    Q / E: camera"
	P.input({"light": ["F", "joy:y"]})
	rng.seed = 387
	P.environment(self, "dusk")
	P.terrain(self, ground, 90, func(_x, _z, y): return Color(0.22, 0.36, 0.17).lerp(Color(0.42, 0.4, 0.33), clampf((y + 2.0) / 9.0, 0.0, 1.0)))
	# The five highest of the hills' points on a grid, spaced out: the beacons.
	var tops: Array = []
	for i in 400:
		var x := -38.0 + (i % 20) * 4.0
		var z := -38.0 + int(i / 20) * 4.0
		tops.append(Vector3(x, ground(x, z), z))
	tops.sort_custom(func(a, b): return a.y > b.y)
	var places: Array = []
	for t in tops:
		if places.size() < 5 and P.spaced(places, t, 22.0) and Vector2(t.x, t.z).length() > 8.0:
			places.append(t)
	var stone := P.mat(Color(0.42, 0.41, 0.4), 0.95, {"flat": true})
	var wood := P.mat(Color(0.35, 0.22, 0.12), 0.9)
	for p in places:
		# (a cairn 1.3 m high from 0.3 m into the hill, its body at its middle; a pile of wood on it)
		var cairn := P.cylinder(self, p - Vector3(0, 0.3, 0), 1.1, 1.3, stone, true, 0.7, 7)
		P.box(cairn, Vector3(0, 0.775, 0), Vector3(0.9, 0.25, 0.9), wood, false)
		beacons.append({"node": cairn, "top": p + Vector3(0, 1.25, 0), "fire": null})
	var rocks := P.sample(40, func():
		var x := rng.randf_range(-42, 42)
		var z := rng.randf_range(-42, 42)
		var r := Transform3D(Basis.from_scale(Vector3.ONE * rng.randf_range(0.5, 1.3)), Vector3(x, ground(x, z), z))
		return r if Vector2(x, z).length() > 4.0 and P.spaced(places, r.origin, 4.0) else null
	)
	P.multimesh(self, P.sphere_mesh(0.6, 7, 4), stone, rocks)
	P.solids(self, rocks, {"sphere": 0.6})
	P.grass(self, P.sample(14000, func():
		var x := rng.randf_range(-44, 44)
		var z := rng.randf_range(-44, 44)
		var p := Vector3(x, ground(x, z), z)
		return Transform3D(Basis(Vector3.UP, rng.randf() * TAU).scaled(Vector3.ONE * rng.randf_range(0.7, 1.2)), p) if P.spaced(rocks, p, 0.8) and P.spaced(places, p, 1.6) else null
	))
	weather = P.weather(self, "drizzle", 40.0)
	sparks = P.burst(self, Color(1.0, 0.6, 0.2))
	var pl := P.Character.new()
	P.figure(pl.visual, Color(0.25, 0.4, 0.7))
	add_child(pl)
	P.foliage_pusher(pl, 0.5)
	var cam := P.FollowCamera.new()
	cam.target = pl
	add_child(cam)
	pl.camera = cam
	player = pl
	camera = cam
	var h := P.hud(ui)
	hud = h
	info = P.label(h.left, "")
	hint = P.label(h.left, "")
	storm_bar = P.bar(h.right, Color(0.55, 0.65, 0.85))


func _reset() -> void:
	storm_time = 0.0
	for b in beacons:
		if b.fire != null:
			b.fire.queue_free()
			b.fire = null
	if lightning != null:
		lightning.queue_free()
		lightning = null
	_set_storm(0.0)
	player.place(Vector3(0, ground(0, 0) + 0.1, 0))


## The storm's strength, 0 (a drizzle) to 1 (the storm): the rain, its wetness and the wind; lightning from 0.7.
func _set_storm(s: float) -> void:
	if weather == null:
		return
	var rain: Node = weather.get_node_or_null("Rain")
	if rain != null:
		rain.set("rain", lerpf(0.25, 1.0, s))
		rain.set("wetness", lerpf(0.5, 1.0, s))
		rain.set("puddles", lerpf(0.1, 0.8, s))
	var wind: Node = weather.get_node_or_null("Wind")
	if wind != null:
		wind.set("speed", lerpf(2.0, 11.0, s))
	if s >= 0.7 and lightning == null and ClassDB.class_exists(&"FellowLightning3D"):
		lightning = ClassDB.instantiate(&"FellowLightning3D")
		lightning.name = "Lightning"
		lightning.set("strikes_per_minute", 6.0)
		weather.add_child(lightning)


func lit() -> int:
	return beacons.filter(func(b): return b.fire != null).size()


## The beacon within reach of the player's feet that is not lit yet, or an empty dictionary.
func beacon_in_reach() -> Dictionary:
	for b in beacons:
		if b.fire == null and P.flat_distance(b.node.global_position, player.global_position) < REACH:
			return b
	return {}


func light(b: Dictionary) -> void:
	b.fire = P.fire(self, b.top, "campfire")
	P.burst_at(sparks, b.top + Vector3(0, 0.4, 0))


func _play(dt: float) -> void:
	storm_time += dt
	var s := clampf(storm_time / STORM_SECONDS, 0.0, 1.0)
	_set_storm(s)
	var near := beacon_in_reach()
	if not near.is_empty() and Input.is_action_just_pressed("light"):
		light(near)
		near = {}
	info.text = "Beacons %d / %d" % [lit(), beacons.size()]
	hint.text = "F: light the beacon" if not near.is_empty() else ""
	storm_bar.value = (1.0 - s) * 100.0
	if lit() == beacons.size():
		finish(true, "The hills are lit!", "Before the storm, in %.0f s." % play_time)
	elif s >= 1.0:
		finish(false, "The storm broke", "%d of %d beacons lit." % [lit(), beacons.size()], Color(0.6, 0.75, 1.0))

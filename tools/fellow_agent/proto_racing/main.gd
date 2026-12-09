extends "res://proto/game.gd"
## The prototyping kit's racing example (milestone 360): a car (FellowEngine's vehicle) round a track of tyre walls,
## three laps against the clock through six gates in turn; a car on its roof or stuck is put back at the last gate.

const P = preload("res://proto/proto.gd")
const LAPS := 3
const WIDTH := 10.0
const LOOP := [Vector3(0, 0, 40), Vector3(-45, 0, 38), Vector3(-70, 0, 5), Vector3(-55, 0, -35), Vector3(-15, 0, -30),
	Vector3(5, 0, -55), Vector3(50, 0, -45), Vector3(68, 0, -5), Vector3(45, 0, 30)]

var frames: Array[Transform3D]
var gates: Array = [] # [frame, arch]
var next_gate := 1
var lap := 1
var lap_start := 0.0
var best := INF
var stuck := 0.0
var glow_on: Material
var glow_off: Material
var info: Label
var clock: Label
var speedo: Label


func _setup() -> void:
	title = "Laps"
	subtitle = "Three laps through the gates, against the clock."
	controls = "W: throttle    S: brake / reverse    A / D: steer    Space: handbrake    Q / E: camera"
	P.environment(self, "day")
	P.box(self, Vector3(0, -0.5, 0), Vector3(260, 1, 220), P.mat(Color(0.33, 0.47, 0.25)))
	frames = P.path(LOOP, 3.0)
	P.road(self, frames, WIDTH)
	var tyres: Array = []
	for f in frames:
		for side in [-1.0, 1.0]:
			tyres.append(Transform3D(Basis(), f.origin + f.basis.x * side * (WIDTH * 0.5 + 1.0)))
	P.multimesh(self, P.cylinder_mesh(0.4, 0.8, -1.0, 10, 1), P.mat(Color(0.1, 0.1, 0.11), 0.9), tyres.map(func(t): return t.translated(Vector3(0, 0.4, 0))))
	P.solids(self, tyres, {"cylinder": [0.4, 0.8], "y": 0.4})
	glow_on = P.mat(Color(1.0, 0.8, 0.2), 0.5, {"emission": Color(1.0, 0.7, 0.1), "emission_energy": 1.5})
	glow_off = P.mat(Color(0.85, 0.85, 0.88), 0.6)
	for k in 6:
		var f: Transform3D = frames[k * frames.size() / 6]
		var arch := Node3D.new()
		arch.transform = f
		add_child(arch)
		for side in [-1.0, 1.0]:
			P.box(arch, Vector3(side * (WIDTH * 0.5 + 0.3), 2.0, 0), Vector3(0.4, 4.0, 0.4), glow_off, false)
		P.box(arch, Vector3(0, 4.2, 0), Vector3(WIDTH + 1.0, 0.5, 0.4), glow_off, false)
		gates.append([f, arch])
	var car := P.car(self, frames[0].origin + Vector3(0, 0.6, 0), Color(0.82, 0.2, 0.14))
	player = car
	var cam := P.FollowCamera.new()
	cam.target = car
	cam.chase = true
	cam.distance = 8.0
	cam.height = 3.2
	cam.look_height = 1.0
	add_child(cam)
	camera = cam
	var h := P.hud(ui)
	hud = h
	info = P.label(h.left, "")
	clock = P.label(h.left, "")
	speedo = P.label(h.right, "", 26)


func _reset() -> void:
	next_gate = 1
	lap = 1
	lap_start = 0.0
	best = INF
	stuck = 0.0
	_put_back(0)
	_light()


# The car at gate k, facing along the road, at rest.
func _put_back(k: int) -> void:
	var f: Transform3D = gates[k][0]
	var fwd := -f.basis.z
	player.place(f.origin + Vector3(0, 0.6, 0), atan2(-fwd.x, -fwd.z))


func _light() -> void:
	for k in gates.size():
		for b in gates[k][1].get_children():
			b.material_override = glow_on if k == next_gate else glow_off


func _play(dt: float) -> void:
	var g: Transform3D = gates[next_gate][0]
	if P.flat_distance(player.global_position, g.origin) < WIDTH * 0.6:
		if next_gate == 0:
			best = minf(best, play_time - lap_start)
			lap_start = play_time
			lap += 1
			if lap > LAPS:
				finish(true, "Finished!", "%d laps in %.1f s; the best %.1f s." % [LAPS, play_time, best])
				return
		next_gate = (next_gate + 1) % gates.size()
		_light()
	# On its roof, or stuck against the tyres: back at the last gate after two seconds.
	stuck = stuck + dt if (not player.upright() or (player.speed_kmh() < 3.0 and Input.get_action_strength("move_forward") > 0.5)) else 0.0
	if stuck > 2.0:
		stuck = 0.0
		_put_back((next_gate - 1 + gates.size()) % gates.size())
	info.text = "Lap %d / %d" % [mini(lap, LAPS), LAPS]
	clock.text = "%.1f s%s" % [play_time - lap_start, "" if best == INF else "   best %.1f" % best]
	speedo.text = "%d km/h" % roundi(player.speed_kmh())

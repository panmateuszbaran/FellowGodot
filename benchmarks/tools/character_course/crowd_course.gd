extends SceneTree
## FellowEngine's course for characters pushing characters (milestone 353, decision 0510): a CharacterBody3D walking
## into others — one standing in its way, a line of five shoulder to shoulder, a crowd of sixteen standing 0.75 m
## apart, one coming at it, one that sets its velocity to zero every tick instead of easing it, one that cannot be
## pushed (rigid_pushed_mass 0), a 20 kg crate (decision 0312's push, by a walker easing its velocity) — and one
## alone. Headless; prints and writes JSON per lane: how far the walker got and
## when it passed the lane's goal, the furthest any of the others was moved, the closest the capsules came (their
## axes; 0.6 m: touching) and the walker's move_and_slide() time.
##
##   godot --headless --path benchmarks/tools/character_course -s crowd_course.gd -- --out=<file.json> [--pushed=70]
##       [--push=500] [--seconds=4]
##
## --push sets every body's rigid_push_force (decision 0312), --pushed their rigid_pushed_mass (decision 0509; the
## "wall" lane's one in the way keeps 0), where the build has them; run_course.py --course=crowd runs both engines.

var _lanes: Array[Dictionary] = []
var _tick := 0
var _ticks := 240
var _out := ""
var _pushed := 70.0
var _push := 500.0

const SETTLE := 20
const WALK := 4.6 ## m/s, the kit's character
const EASE := 14.0 ## 1/s: velocity eased towards the speed wanted, as the kit's character does
const LANES := ["one", "line", "crowd", "head_on", "stubborn", "wall", "crate", "alone"]


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		var v := a.get_slice("=", 1)
		if a.begins_with("--out="):
			_out = v
		elif a.begins_with("--pushed="):
			_pushed = float(v)
		elif a.begins_with("--push="):
			_push = float(v)
		elif a.begins_with("--seconds="):
			_ticks = int(float(v) * 60.0)
	var world := Node3D.new()
	root.add_child(world)
	var z := 0.0
	for lane in LANES:
		_build(world, lane, z)
		z += 10.0


func _body(p_parent: Node, p_at: Vector3, p_pushed: float) -> CharacterBody3D:
	var cb := CharacterBody3D.new()
	var cs := CollisionShape3D.new()
	var cap := CapsuleShape3D.new()
	cap.radius = 0.3
	cap.height = 1.8
	cs.shape = cap
	cs.position.y = 0.9
	cb.add_child(cs)
	cb.position = p_at
	if "rigid_pushed_mass" in cb:
		cb.set("rigid_pushed_mass", p_pushed)
	if "rigid_push_force" in cb:
		cb.set("rigid_push_force", _push)
	p_parent.add_child(cb)
	return cb


func _build(p_parent: Node, p_lane: String, z: float) -> void:
	var floor_body := StaticBody3D.new()
	var fs := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(40.0, 1.0, 8.0)
	fs.shape = box
	floor_body.add_child(fs)
	floor_body.position = Vector3(5.0, -0.5, z)
	p_parent.add_child(floor_body)
	var walker := _body(p_parent, Vector3(0.0, 0.0, z), _pushed)
	# Each body: [node, the velocity it wants (x), whether it sets its velocity outright instead of easing it].
	var bodies := [[walker, WALK, false]]
	var goal := 4.0 # m along the lane: passed the one in the way
	match p_lane:
		"one":
			bodies.append([_body(p_parent, Vector3(2.5, 0.0, z), _pushed), 0.0, false])
		"line": # five abreast, 0.65 m apart (5 cm between shoulders), the walker at the middle one
			for i in 5:
				bodies.append([_body(p_parent, Vector3(2.5, 0.0, z + (i - 2) * 0.65), _pushed), 0.0, false])
		"crowd": # four rows of four, 0.75 m apart (15 cm between shoulders), each a few cm off the grid
			goal = 6.5
			for r in 4:
				for c in 4:
					var jitter := Vector3(sin(r * 7.1 + c * 3.3), 0.0, cos(r * 5.7 + c * 2.9)) * 0.05
					bodies.append([_body(p_parent, Vector3(2.5 + r * 0.75, 0.0, z + (c - 1.5) * 0.75) + jitter, _pushed),
							0.0, false])
		"head_on":
			bodies.append([_body(p_parent, Vector3(5.0, 0.0, z), _pushed), -WALK, false])
		"stubborn": # sets its velocity to zero every tick
			bodies.append([_body(p_parent, Vector3(2.5, 0.0, z), _pushed), 0.0, true])
		"wall": # cannot be pushed
			bodies.append([_body(p_parent, Vector3(2.5, 0.0, z), 0.0), 0.0, false])
		"crate": # a 20 kg crate, 0.8 m, friction 0.6
			var crate := RigidBody3D.new()
			var cs := CollisionShape3D.new()
			var cbox := BoxShape3D.new()
			cbox.size = Vector3(0.8, 0.8, 0.8)
			cs.shape = cbox
			crate.add_child(cs)
			crate.mass = 20.0
			crate.physics_material_override = PhysicsMaterial.new()
			crate.physics_material_override.friction = 0.6
			crate.position = Vector3(2.5, 0.4, z)
			p_parent.add_child(crate)
			bodies.append([crate, 0.0, false])
	var lane := {"lane": p_lane, "bodies": bodies, "z": z, "us": 0, "moves": 0, "closest": 99.0,
			"starts": bodies.slice(1).map(func(b): return b[0].position), "reached": -1.0, "goal": goal, "pushes": 0, "push_impulse": 0.0}
	_lanes.append(lane)
	for b in bodies: # decision 0514: the pushes the characters got from characters, counted per lane
		if b[0] is CharacterBody3D and b[0].has_signal("pushed"):
			b[0].connect("pushed", func(by: Node3D, impulse: Vector3, _at: Vector3):
				if by is CharacterBody3D:
					lane.pushes += 1
					lane.push_impulse += impulse.length())


func _physics_process(p_delta: float) -> bool:
	_tick += 1
	for lane in _lanes:
		var bodies: Array = lane.bodies
		for b in bodies:
			var cb := b[0] as CharacterBody3D
			if cb == null:
				continue
			var want: float = b[1] if _tick > SETTLE else 0.0
			var v := cb.velocity
			if cb.is_on_floor():
				if b[2]:
					v.x = want
					v.z = 0.0
				else:
					var k := minf(1.0, EASE * p_delta)
					v.x = lerpf(v.x, want, k)
					v.z = lerpf(v.z, 0.0, k)
			v.y -= 9.8 * p_delta
			cb.velocity = v
			var t0 := Time.get_ticks_usec()
			cb.move_and_slide()
			if _tick > SETTLE and cb == bodies[0][0]:
				lane.us += Time.get_ticks_usec() - t0
				lane.moves += 1
		if _tick <= SETTLE:
			continue
		var w: CharacterBody3D = bodies[0][0]
		for i in range(1, bodies.size()):
			var o: Node3D = bodies[i][0]
			lane.closest = minf(lane.closest, Vector2(w.position.x - o.position.x, w.position.z - o.position.z).length())
		if lane.reached < 0.0 and w.position.x >= lane.goal:
			lane.reached = float(_tick - SETTLE) / 60.0
	if _tick > _ticks + SETTLE:
		_finish()
		return true
	return false


func _finish() -> void:
	var rows := []
	for lane in _lanes:
		var bodies: Array = lane.bodies
		var w: CharacterBody3D = bodies[0][0]
		var moved_most := 0.0 # the furthest any of the others was moved from where it stood
		for i in range(1, bodies.size()):
			var o: Node3D = bodies[i][0]
			var start: Vector3 = lane.starts[i - 1]
			moved_most = maxf(moved_most, Vector2(o.position.x - start.x, o.position.z - start.z).length())
		var row := {"lane": lane.lane, "walker_x": snappedf(w.position.x, 0.001),
				"walker_z": snappedf(w.position.z - lane.z, 0.001),
				"goal": lane.goal, "reached": snappedf(lane.reached, 0.001), "moved_most": snappedf(moved_most, 0.001),
				"closest": snappedf(lane.closest, 0.001), "on_floor": w.is_on_floor(),
				"us_per_move": snappedf(float(lane.us) / maxf(lane.moves, 1), 0.01), "pushes": lane.pushes,
				"push_impulse": snappedf(lane.push_impulse, 0.1)}
		rows.append(row)
		print("%-9s walker x %6.2f z %+5.2f  %.1f m at %5.2f s  others moved %5.2f m  closest %5.3f m  floor %d  %.1f us  pushes %d, %.0f kg m/s" % [
				row.lane, row.walker_x, row.walker_z, row.goal, row.reached, row.moved_most, row.closest, int(row.on_floor),
				row.us_per_move, row.pushes, row.push_impulse])
	if _out != "":
		var f := FileAccess.open(_out, FileAccess.WRITE)
		f.store_string(JSON.stringify({"engine": ProjectSettings.get_setting("physics/3d/physics_engine"), "pushed": _pushed,
				"push": _push, "rows": rows}, "  "))

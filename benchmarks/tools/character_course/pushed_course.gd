extends SceneTree
## FellowEngine's course for characters pushed by rigid bodies (milestone 352, decision 0509): CharacterBody3D capsules
## standing (or walking) while rigid bodies come at them — a ball, a boulder, a crate sliding on ice, a log on a rope —
## and three lanes that must not change: walking into a resting crate (decision 0312's push), standing on a sliding
## platform (the floor's velocity) and standing alone (a crate resting far off: the query's cost with nothing near). Headless; prints and writes JSON per lane: how far the body was moved, its largest
## speed, the object's speed before and after meeting it, and move_and_slide()'s time.
##
##   godot --headless --path benchmarks/tools/character_course -s pushed_course.gd -- --out=<file.json> [--pushed=80]
##       [--push=500] [--seconds=4]
##
## --pushed sets CharacterBody3D.rigid_pushed_mass (0: stock's, the body an immovable wall to the physics step), --push
## rigid_push_force (decision 0312), where the build has them; run_course.py --course=pushed runs both physics engines.

var _chars: Array[CharacterBody3D] = []
var _info: Array[Dictionary] = []
var _tick := 0
var _ticks := 240
var _out := ""
var _pushed := 0.0
var _push := 500.0

const SETTLE := 20
const LANES := ["ball", "boulder", "crate_ice", "log", "walk_into_crate", "platform", "alone"]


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
		z += 8.0
	print("pushed course: engine %s, pushed mass %s kg, push %s N" % [ProjectSettings.get_setting("physics/3d/physics_engine"),
			str(_pushed), str(_push)])


func _static_box(p_parent: Node, p_center: Vector3, p_size: Vector3, p_friction := 1.0) -> StaticBody3D:
	var sb := StaticBody3D.new()
	var cs := CollisionShape3D.new()
	var bs := BoxShape3D.new()
	bs.size = p_size
	cs.shape = bs
	sb.add_child(cs)
	sb.position = p_center
	var pm := PhysicsMaterial.new()
	pm.friction = p_friction
	sb.physics_material_override = pm
	p_parent.add_child(sb)
	return sb


func _rigid(p_parent: Node, p_shape: Shape3D, p_center: Vector3, p_mass: float, p_friction := 0.6) -> RigidBody3D:
	var rb := RigidBody3D.new()
	var cs := CollisionShape3D.new()
	cs.shape = p_shape
	rb.add_child(cs)
	rb.mass = p_mass
	var pm := PhysicsMaterial.new()
	pm.friction = p_friction
	rb.physics_material_override = pm
	rb.position = p_center
	p_parent.add_child(rb)
	return rb


func _build(p_parent: Node, p_lane: String, z: float) -> void:
	var ice := p_lane == "crate_ice"
	_static_box(p_parent, Vector3(0.0, -0.5, z), Vector3(30.0, 1.0, 6.0), 0.0 if ice else 1.0)
	var start := Vector3(0.0, 0.0, z)
	var walk := 0.0
	var obj: RigidBody3D
	var launch := Vector3.ZERO # the object's velocity when the lane starts
	match p_lane:
		"ball": # 10 kg, 0.3 m, rolled at 5 m/s from 4 m
			var s := SphereShape3D.new()
			s.radius = 0.3
			obj = _rigid(p_parent, s, Vector3(-4.0, 0.3, z), 10.0)
			launch = Vector3(5.0, 0.0, 0.0)
		"boulder": # 400 kg, 0.8 m, rolled at 4 m/s
			var s := SphereShape3D.new()
			s.radius = 0.8
			obj = _rigid(p_parent, s, Vector3(-5.0, 0.8, z), 400.0)
			launch = Vector3(4.0, 0.0, 0.0)
		"crate_ice": # 60 kg sliding at 4 m/s on ice (the floor and the crate without friction)
			var b := BoxShape3D.new()
			b.size = Vector3(0.8, 0.8, 0.8)
			obj = _rigid(p_parent, b, Vector3(-4.0, 0.4, z), 60.0, 0.0)
			launch = Vector3(4.0, 0.0, 0.0)
		"log": # a 50 kg log on a 3 m rope (a pin from a beam), let go level: it swings through where the body stands
			var beam := _static_box(p_parent, Vector3(0.0, 4.2, z), Vector3(0.4, 0.2, 0.4))
			var b := BoxShape3D.new()
			b.size = Vector3(0.5, 0.5, 1.2)
			obj = _rigid(p_parent, b, Vector3(-3.0, 4.0, z), 50.0)
			var pin := PinJoint3D.new()
			pin.position = Vector3(0.0, 4.0, z)
			p_parent.add_child(pin)
			pin.node_a = pin.get_path_to(beam)
			pin.node_b = pin.get_path_to(obj)
			start = Vector3(0.6, 0.0, z)
		"walk_into_crate": # decision 0312's lane: the body walks into a resting 20 kg crate
			var b := BoxShape3D.new()
			b.size = Vector3(0.8, 0.8, 0.8)
			obj = _rigid(p_parent, b, Vector3(1.5, 0.4, z), 20.0)
			walk = 1.6
		"platform": # the body stands on a 200 kg slab sliding at 1 m/s on ice
			_static_box(p_parent, Vector3(0.0, 0.005, z), Vector3(30.0, 0.01, 6.0), 0.0)
			var b := BoxShape3D.new()
			b.size = Vector3(3.0, 0.3, 3.0)
			obj = _rigid(p_parent, b, Vector3(0.0, 0.16, z), 200.0, 0.0)
			launch = Vector3(1.0, 0.0, 0.0)
			start = Vector3(0.0, 0.32, z)
		"alone": # nothing comes: a crate resting 8 m off
			var b := BoxShape3D.new()
			b.size = Vector3(0.8, 0.8, 0.8)
			obj = _rigid(p_parent, b, Vector3(8.0, 0.4, z), 20.0)
	var cb := CharacterBody3D.new()
	var cs := CollisionShape3D.new()
	var cap := CapsuleShape3D.new()
	cap.radius = 0.3
	cap.height = 1.8
	cs.shape = cap
	cs.position.y = 0.9
	cb.add_child(cs)
	cb.position = start
	if "rigid_pushed_mass" in cb:
		cb.set("rigid_pushed_mass", _pushed)
	if "rigid_push_force" in cb:
		cb.set("rigid_push_force", _push)
	p_parent.add_child(cb)
	_chars.append(cb)
	var inf := {"lane": p_lane, "walk": walk, "obj": obj, "start": start, "launch": launch, "obj_start": obj.position,
			"max_speed": 0.0, "us": 0, "moves": 0, "obj_before": 0.0, "obj_after": 0.0, "met": -1, "pushed": 0,
			"pushed_impulse": 0.0, "pushed_by_obj": true}
	_info.append(inf)
	if cb.has_signal("pushed"): # decision 0514: what pushed it and the momentum it gave
		cb.connect("pushed", func(by: Node3D, impulse: Vector3, _at: Vector3):
			inf.pushed += 1
			inf.pushed_impulse += impulse.length()
			inf.pushed_by_obj = inf.pushed_by_obj and by == obj)


func _physics_process(p_delta: float) -> bool:
	_tick += 1
	for i in _chars.size():
		var cb := _chars[i]
		var inf := _info[i]
		var obj: RigidBody3D = inf.obj
		if _tick == SETTLE:
			obj.linear_velocity = inf.launch
			if inf.lane == "ball" or inf.lane == "boulder":
				var r: float = (obj.get_child(0) as CollisionShape3D).shape.radius
				obj.angular_velocity = Vector3(0, 0, -inf.launch.x / r) # rolling
		var v := cb.velocity
		# The body's own wish: standing (its velocity damped on the floor as a person's would be), or walking.
		if cb.is_on_floor():
			v.x = inf.walk if inf.walk > 0.0 and _tick > SETTLE else move_toward(v.x, 0.0, 8.0 * p_delta)
			v.z = move_toward(v.z, 0.0, 8.0 * p_delta)
		else:
			v.y -= 9.8 * p_delta
		cb.velocity = v
		var t0 := Time.get_ticks_usec()
		cb.move_and_slide()
		if _tick <= SETTLE:
			continue
		inf.us += Time.get_ticks_usec() - t0
		inf.moves += 1
		var hs := Vector2(cb.velocity.x, cb.velocity.z).length()
		inf.max_speed = maxf(inf.max_speed, hs)
		var ov := obj.linear_velocity.x
		if inf.met < 0:
			if obj.global_position.distance_to(cb.global_position + Vector3(0, 0.9, 0)) < 1.6 and inf.lane != "platform" and inf.lane != "alone":
				inf.met = _tick
				inf.obj_before = ov
		elif _tick == inf.met + 45:
			inf.obj_after = ov
	if _tick > _ticks + SETTLE:
		_finish()
		return true
	return false


func _finish() -> void:
	var rows := []
	for i in _chars.size():
		var inf := _info[i]
		var cb := _chars[i]
		var obj: RigidBody3D = inf.obj
		var moved: Vector3 = cb.global_position - inf.start
		var row := {"lane": inf.lane, "body_moved": snappedf(Vector2(moved.x, moved.z).length(), 0.001),
				"body_moved_x": snappedf(moved.x, 0.001), "body_max_speed": snappedf(inf.max_speed, 0.001),
				"object_moved": snappedf(obj.global_position.x - inf.obj_start.x, 0.001),
				"object_before": snappedf(inf.obj_before, 0.001), "object_after": snappedf(inf.obj_after, 0.001),
				"on_floor": cb.is_on_floor(), "us_per_move": snappedf(float(inf.us) / maxf(inf.moves, 1), 0.01),
				"pushed": inf.pushed, "pushed_impulse": snappedf(inf.pushed_impulse, 0.01), "pushed_by_obj": inf.pushed_by_obj}
		rows.append(row)
		print("%-16s body %6.2f m (x %+6.2f) top %5.2f m/s  object %6.2f m, %+5.2f -> %+5.2f m/s  floor %d  %.1f us  pushed %d, %.1f kg m/s%s" % [
				row.lane, row.body_moved, row.body_moved_x, row.body_max_speed, row.object_moved, row.object_before,
				row.object_after, int(row.on_floor), row.us_per_move, row.pushed, row.pushed_impulse,
				"" if row.pushed_by_obj else " (not all by the object)"])
	if _out != "":
		var f := FileAccess.open(_out, FileAccess.WRITE)
		f.store_string(JSON.stringify({"engine": ProjectSettings.get_setting("physics/3d/physics_engine"), "pushed": _pushed,
				"push": _push, "rows": rows}, "  "))
	quit()

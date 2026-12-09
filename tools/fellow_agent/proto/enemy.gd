extends CharacterBody3D
## The prototyping kit's enemy (milestone 345): wanders round its home, chases `target` when it comes within `sight` and
## can be seen, gives up past `give_up` (or `leash` from home) and walks back. It chases only a target that is
## controllable (game.gd's player in play), so on the title and end screens it wanders.
##
##     var e := P.Enemy.new()
##     P.sphere(e.visual, Vector3(0, 0.6, 0), 0.6, P.mat(Color.RED), false)   # what it looks like: anything under `visual`
##     add_child(e)
##     e.place(Vector3(10, 0, 4))          # its feet, and its home
##     e.target = player
##     ...in _play(): if e.touches(player) and player.hit(e.global_position): hearts -= 1
##
## `state` is "wander", "chase" or "return"; the signals spotted and lost tell when it starts and stops chasing.
## It walks with move_and_slide() (on the world's layer). With a navigation mesh in its world (P.navigation(), milestone
## 346) it follows a path round walls to where it goes; without one, straight, and walls stop it. Stuck for a second
## either way, it picks another way. With FellowEngine's bodies it has a `weight` (milestone 355): a boulder knocks it,
## the kit's character shoves it. `sight = 0` and no target: a passer-by in a crowd; with `avoidance` (milestone 356)
## it steps aside from the others that avoid, before they touch (NavigationServer3D's agents on its world's map).

signal spotted ## began chasing the target
signal lost ## stopped chasing (out of sight, too far, or the target no longer controllable)

@export var speed := 2.2 ## m/s wandering and going home
@export var chase_speed := 4.0 ## m/s chasing (the kit's character walks 4.6, runs 7.5)
@export var sight := 8.0 ## m: a target nearer than this, with nothing in between, is chased
@export var give_up := 14.0 ## m: a target further than this is let go
@export var leash := 24.0 ## m from home: it goes back from further
@export var wander_radius := 7.0 ## m round home where it wanders
@export var rest := Vector2(0.4, 2.0) ## seconds it stands between wanders (from, to)
@export var reach := 1.1 ## m (on the ground plane, plus the heights' overlap): touches()
@export var see_through_walls := false ## false: a ray from its eyes to the target's chest must be clear to spot it
@export var gravity := 21.0
@export var turn_rate := 9.0 ## how fast `visual` turns (1/s)
@export var eye_height := 1.0
@export var use_navigation := true ## follow the world's navigation mesh when there is one
@export var step_height := 0.3 ## m: steps it walks up and down (FellowEngine's floor_step_height)
@export var weight := 70.0 ## kg: what a rolling boulder or a character walking into it has to move (rigid_pushed_mass; 0: a wall)
@export var stagger := 1.0 ## how far a push tilts `visual` (FellowEngine's `pushed` signal, milestone 361; 0: never)
@export var avoidance := false: ## steps aside from the others that avoid (and the kit's character with `avoided`), as a crowd does
	set(v):
		avoidance = v
		if is_inside_tree():
			_agent_update()

var target: Node3D ## what it chases
var visual: Node3D ## its looks, turned the way it moves ("Visual")
var home := Vector3.ZERO ## where it wanders round and goes back to (place() sets it)
var state := "wander"
var rng := RandomNumberGenerator.new() ## its wandering (seed it for the same walks every run)
var facing := 0.0

var _goal := Vector3.ZERO
var _resting := 0.0
var _stuck := 0.0
var _path := PackedVector3Array()
var _path_index := 0
var _path_goal := Vector3.INF
var _repath := 0.0
var _agent := RID() # milestone 356: its NavigationServer3D avoidance agent while `avoidance` is on
var lean = preload("lean.gd").new() ## `visual`'s tilt by pushes (lean.gd): lean.degrees()
var _safe := Vector3.ZERO
var _safe_tick := -10
var _tick := 0


func _init(radius := 0.45, height := 1.2) -> void:
	name = "Enemy"
	floor_snap_length = 0.45
	var cs := CollisionShape3D.new()
	var cap := CapsuleShape3D.new()
	cap.radius = radius
	cap.height = maxf(height, radius * 2.0)
	cs.shape = cap
	cs.position.y = cap.height * 0.5
	add_child(cs)
	visual = Node3D.new()
	visual.name = "Visual"
	add_child(visual)
	# Milestone 358 (decision 0515): grass and bushes part about its legs (FellowEngine's; nothing elsewhere).
	if ClassDB.class_exists(&"FellowFoliagePusher3D"):
		var push: Node3D = ClassDB.instantiate(&"FellowFoliagePusher3D")
		push.name = "FoliagePusher"
		push.position.y = 0.3
		push.set("radius", cap.radius + 0.1)
		add_child(push)
	# Milestone 374: footprints in FellowEngine's snow (P.weather), its meshes not taken for roofs by the shelter.
	add_child(preload("feet.gd").new())


func _ready() -> void:
	# FellowEngine's (decisions 0311, 0509, 0510); on another engine it walks as stock's, a wall to what comes at it.
	for p in [["floor_step_height", step_height], ["rigid_pushed_mass", weight]]:
		if p[0] in self:
			set(p[0], p[1])
	_agent_update()
	if has_signal(&"pushed"): # milestone 361: FellowEngine's CharacterBody3D (decision 0514)
		connect(&"pushed", func(_by, impulse: Vector3, _at): lean.push(impulse, weight, stagger))


func _exit_tree() -> void:
	if _agent.is_valid():
		NavigationServer3D.free_rid(_agent)
		_agent = RID()


# Milestone 356: an avoidance agent of the world's navigation map (RVO on the ground plane): the velocity it wants each
# tick in, the velocity that keeps clear of the others out (the next tick's).
func _agent_update() -> void:
	if avoidance and not _agent.is_valid():
		var cap := (get_child(0) as CollisionShape3D).shape as CapsuleShape3D
		_agent = NavigationServer3D.agent_create()
		NavigationServer3D.agent_set_map(_agent, get_world_3d().navigation_map)
		NavigationServer3D.agent_set_radius(_agent, cap.radius + 0.12)
		NavigationServer3D.agent_set_max_speed(_agent, maxf(speed, chase_speed))
		NavigationServer3D.agent_set_neighbor_distance(_agent, 3.0)
		NavigationServer3D.agent_set_max_neighbors(_agent, 10)
		NavigationServer3D.agent_set_time_horizon_agents(_agent, 1.2)
		NavigationServer3D.agent_set_avoidance_priority(_agent, 0.5)
		NavigationServer3D.agent_set_position(_agent, global_position)
		NavigationServer3D.agent_set_avoidance_callback(_agent, func(v: Vector3):
			_safe = v
			_safe_tick = _tick)
		NavigationServer3D.agent_set_avoidance_enabled(_agent, true)
	elif not avoidance and _agent.is_valid():
		NavigationServer3D.free_rid(_agent)
		_agent = RID()


## Puts it at `pos` (its feet), still, wandering round it.
func place(pos: Vector3) -> void:
	if is_inside_tree():
		global_position = pos
	else:
		position = pos
	home = pos
	_goal = pos
	_resting = rng.randf_range(rest.x, rest.y)
	velocity = Vector3.ZERO
	_enter("wander")


func _enter(s: String) -> void:
	if s == state:
		return
	if s == "chase":
		spotted.emit()
	elif state == "chase":
		lost.emit()
	state = s
	_stuck = 0.0
	_path.clear()


## True while `body` is within reach (the ground plane's distance, and their heights overlapping).
func touches(body: Node3D, height := 1.8) -> bool:
	var d := body.global_position - global_position
	return Vector2(d.x, d.z).length() < reach and d.y < height and -d.y < height


func _hunting() -> bool:
	if target == null or not target.is_inside_tree():
		return false
	return not ("controllable" in target) or target.controllable


func _can_see() -> bool:
	if see_through_walls:
		return true
	var from := global_position + Vector3.UP * eye_height
	var to := target.global_position + Vector3.UP * 1.0
	var q := PhysicsRayQueryParameters3D.create(from, to, collision_mask)
	q.exclude = [get_rid()]
	if target is CollisionObject3D:
		q.exclude.append((target as CollisionObject3D).get_rid())
	return get_world_3d().direct_space_state.intersect_ray(q).is_empty()


func _flat(a: Vector3, b: Vector3) -> float:
	return Vector2(a.x - b.x, a.z - b.z).length()


func _map() -> RID:
	if not use_navigation:
		return RID()
	var map := get_world_3d().navigation_map
	if NavigationServer3D.map_get_iteration_id(map) == 0 or NavigationServer3D.map_get_regions(map).is_empty():
		return RID() # no navigation mesh (or not synchronized yet): straight there
	return map


## The point to walk to now on the way to `goal`: the next corner of a path round the walls (found again every 0.4 s, or
## when the goal moved a metre), or the goal itself without a navigation mesh.
func _next_point(goal: Vector3, dt: float) -> Vector3:
	var map := _map()
	if not map.is_valid():
		return goal
	_repath -= dt
	if _path.is_empty() or _repath <= 0.0 or _path_goal.distance_to(goal) > 1.0:
		_path = NavigationServer3D.map_get_path(map, global_position, goal, true)
		_path_index = 0
		_path_goal = goal
		_repath = 0.4
	while _path_index < _path.size() and _flat(global_position, _path[_path_index]) < 0.35:
		_path_index += 1
	return _path[_path_index] if _path_index < _path.size() else goal


func _physics_process(dt: float) -> void:
	var pos := global_position
	var hunting := _hunting()
	var to_target := _flat(pos, target.global_position) if hunting else INF
	match state:
		"wander":
			if hunting and to_target < sight and _flat(pos, home) < leash and _can_see():
				_enter("chase")
		"chase":
			if not hunting or to_target > give_up or _flat(pos, home) > leash:
				_enter("return")
		"return":
			if hunting and to_target < sight * 0.6 and _flat(pos, home) < leash * 0.5 and _can_see():
				_enter("chase")
			elif _flat(pos, home) < 1.0:
				_enter("wander")
				_goal = pos
				_resting = rng.randf_range(rest.x, rest.y)
	var want := Vector3.ZERO
	var v := speed
	if state == "chase":
		_goal = target.global_position
		v = chase_speed
	elif state == "return":
		_goal = home
	elif _flat(pos, _goal) < 0.6:
		# Arrived: stand a while, then somewhere else round home.
		_resting -= dt
		if _resting <= 0.0:
			var a := rng.randf() * TAU
			var r := sqrt(rng.randf()) * wander_radius
			_goal = home + Vector3(sin(a) * r, 0, cos(a) * r)
			var map := _map()
			if map.is_valid():
				_goal = NavigationServer3D.map_get_closest_point(map, _goal) # somewhere it can stand
			_resting = rng.randf_range(rest.x, rest.y)
	var d := _goal - pos
	d.y = 0.0
	if d.length() > (reach * 0.9 if state == "chase" else 0.5): # chasing, it stops within reach (not pushing)
		d = _next_point(_goal, dt) - pos
		d.y = 0.0
		want = d.normalized() * v if d.length() > 0.01 else Vector3.ZERO
		facing = atan2(want.x, want.z) if want.length() > 0.0 else facing
	_tick += 1
	if _agent.is_valid():
		# The velocity the avoidance worked out from last tick's (a tick late), then this tick's wish for the next.
		var wanted := want
		if _tick - _safe_tick <= 2 and (want.length() > 0.05 or _safe.length() > 0.05):
			want = Vector3(_safe.x, 0.0, _safe.z)
		NavigationServer3D.agent_set_position(_agent, global_position)
		NavigationServer3D.agent_set_velocity(_agent, wanted)
	velocity.x = lerpf(velocity.x, want.x, minf(1.0, 10.0 * dt))
	velocity.z = lerpf(velocity.z, want.z, minf(1.0, 10.0 * dt))
	velocity.y = 0.0 if is_on_floor() else velocity.y - gravity * dt
	move_and_slide()
	visual.rotation.y = lerp_angle(visual.rotation.y, facing, minf(1.0, turn_rate * dt))
	lean.step(dt, visual)
	# Walking into something (a wall, a rock) for a second: wandering, somewhere else; chasing, it gives up; going home,
	# it wanders from where it is (round its home still).
	var moved := _flat(global_position, pos)
	_stuck = _stuck + dt if want.length() > 0.1 and moved < want.length() * dt * 0.25 else 0.0
	if _stuck > 1.0:
		_stuck = 0.0
		if state == "chase":
			_enter("return")
		else:
			_enter("wander")
			var a := rng.randf() * TAU
			_goal = pos + Vector3(sin(a), 0, cos(a)) * 2.0
			_resting = 0.0

extends CharacterBody3D
## The prototyping kit's third-person character (milestone 342): a capsule that walks, runs and jumps with the
## actions move_left / move_right / move_forward / move_back, sprint and jump (P.DEFAULT_INPUT), relative to
## `camera`'s yaw (the kit's FollowCamera) or its view, turning its `visual` the way it goes.
##
##     player = P.Character.new()
##     P.figure(player.visual, Color(0.18, 0.36, 0.56))   # what it looks like: anything under `visual`
##     add_child(player)
##     player.place(Vector3(0, 2, 0))
##
## The game changes `speed_scale` (wading: 0.55), calls `hit(from)` (knocked back, then blinking and safe for a
## while), reads `facing`; game.gd turns `controllable` off outside play (it still falls and settles).
## With FellowEngine's CharacterBody3D (milestone 347) it climbs steps up to `step_height` (stairs, kerbs, stones),
## pushes rigid bodies it walks into (crates, balls) with up to `push_force` and weighs on what it stands on; the
## signals jumped and landed(speed) are for the game's sounds. Milestone 355: rigid bodies coming at it knock it and
## characters with a weight (the kit's enemies) are shoved, both by its `weight` (decisions 0509, 0510).

signal jumped
signal landed(speed: float) ## the fall's speed (m/s) as it touched the ground

@export var speed := 4.6 ## m/s walking
@export var sprint_speed := 7.5 ## m/s with sprint held
@export var jump_velocity := 8.2 ## m/s up
@export var gravity := 21.0 ## m/s² (more than the world's 9.8: a game's jump feels better short)
@export var acceleration := 14.0 ## how fast it reaches its speed on the ground (1/s)
@export var air_acceleration := 4.0 ## and in the air
@export var turn_rate := 12.0 ## how fast `visual` turns (1/s)
@export var step_height := 0.3 ## m: steps it walks up and down (FellowEngine's floor_step_height; 0: none)
@export var push_force := 450.0 ## N: the most it pushes a rigid body with (rigid_push_force; 0: none, as a wall)
@export var weight := 70.0 ## kg: on a rigid body it stands on, and for one coming at it (rigid_standing_mass, rigid_pushed_mass)
@export var trample := 0.6: ## how far the grass it walks over lies down after it, standing up over 20 s (milestone 363; 0: not at all)
	set(v):
		trample = v
		if get_node_or_null("FoliagePusher"):
			$FoliagePusher.set("trample", v)
@export var stagger := 1.0 ## how far a push tilts `visual` (FellowEngine's `pushed` signal, milestone 361; 0: never)

var controllable := true ## reads the actions; false: no input (game.gd: outside play)
var camera: Node3D ## movement relative to its `yaw` (FollowCamera) or its view; none: -Z forward
var visual: Node3D ## the character's looks, turned the way it moves ("Visual")
var speed_scale := 1.0 ## the game's slowing (water, mud) or haste
var invulnerable := 0.0 ## seconds left after hit(): `visual` blinks, hit() does nothing
var facing := 0.0 ## the way it last moved (a yaw: atan2(x, z))
var moving := Vector2.ZERO ## the input this frame (x right, y forward), for the game's animation
var avoided := false: ## the kit's enemies with `avoidance` (a crowd) step aside from it (milestone 356); its own way unchanged
	set(v):
		avoided = v
		if is_inside_tree():
			_agent_update()
var _agent := RID()
var lean = preload("lean.gd").new() ## `visual`'s tilt by pushes (lean.gd): lean.degrees()


func _init(radius := 0.38, height := 1.75) -> void:
	name = "Player"
	floor_snap_length = 0.45
	var cs := CollisionShape3D.new()
	var cap := CapsuleShape3D.new()
	cap.radius = radius
	cap.height = height
	cs.shape = cap
	cs.position.y = height * 0.5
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
		push.set("trample", trample) # milestone 363: a path that lasts (decision 0520)
		add_child(push)
	# Milestone 374: footprints in FellowEngine's snow (P.weather), its meshes not taken for roofs by the shelter.
	add_child(preload("feet.gd").new())


func _ready() -> void:
	# FellowEngine's (decisions 0311, 0312, 0509); on another engine the character walks as stock's.
	for p in [["floor_step_height", step_height], ["rigid_push_force", push_force], ["rigid_standing_mass", weight],
			["rigid_pushed_mass", weight]]:
		if p[0] in self:
			set(p[0], p[1])
	_agent_update()
	if has_signal(&"pushed"): # milestone 361: FellowEngine's CharacterBody3D (decision 0514)
		connect(&"pushed", func(_by, impulse: Vector3, _at): lean.push(impulse, weight, stagger))


func _exit_tree() -> void:
	if _agent.is_valid():
		NavigationServer3D.free_rid(_agent)
		_agent = RID()


# Milestone 356: an avoidance agent the crowd yields to (the highest priority: it is not turned aside itself).
func _agent_update() -> void:
	if avoided and not _agent.is_valid():
		var cap := (get_child(0) as CollisionShape3D).shape as CapsuleShape3D
		_agent = NavigationServer3D.agent_create()
		NavigationServer3D.agent_set_map(_agent, get_world_3d().navigation_map)
		NavigationServer3D.agent_set_radius(_agent, cap.radius + 0.12)
		NavigationServer3D.agent_set_max_speed(_agent, sprint_speed)
		NavigationServer3D.agent_set_avoidance_priority(_agent, 1.0)
		NavigationServer3D.agent_set_position(_agent, global_position)
		NavigationServer3D.agent_set_avoidance_enabled(_agent, true)
	elif not avoided and _agent.is_valid():
		NavigationServer3D.free_rid(_agent)
		_agent = RID()


## Puts it at `pos` (its feet), still.
func place(pos: Vector3) -> void:
	if is_inside_tree():
		global_position = pos
	else:
		position = pos
	velocity = Vector3.ZERO
	invulnerable = 0.0


## Knocked away from `from` (and up), then safe for `seconds`. False (nothing happens) while still safe. `strength` and
## `lift` 0: the velocity left alone — what hit it knocked it already (a boulder, with FellowEngine's bodies).
func hit(from: Vector3, strength := 9.0, lift := 5.0, seconds := 2.0) -> bool:
	if invulnerable > 0.0:
		return false
	invulnerable = seconds
	if strength <= 0.0 and lift <= 0.0:
		return true
	var away := global_position - from
	away.y = 0.0
	away = away.normalized() if away.length() > 0.001 else Vector3.BACK
	velocity = away * strength + Vector3.UP * lift
	return true


## The camera's forward and right on the ground plane.
func _axes() -> Array[Vector3]:
	var yaw := 0.0
	if camera != null:
		yaw = camera.get("yaw") if "yaw" in camera else camera.global_rotation.y
	return [Vector3(-sin(yaw), 0, -cos(yaw)), Vector3(cos(yaw), 0, -sin(yaw))]


func _physics_process(dt: float) -> void:
	moving = Vector2.ZERO
	var run := false
	if controllable:
		var v := Input.get_vector("move_left", "move_right", "move_back", "move_forward")
		moving = v
		run = Input.is_action_pressed("sprint")
	var ax := _axes()
	var want := (ax[0] * moving.y + ax[1] * moving.x) * (sprint_speed if run else speed) * speed_scale
	var acc := acceleration if is_on_floor() else air_acceleration
	velocity.x = lerpf(velocity.x, want.x, minf(1.0, acc * dt))
	velocity.z = lerpf(velocity.z, want.z, minf(1.0, acc * dt))
	if moving.length() > 0.1:
		facing = atan2(want.x, want.z)
	visual.rotation.y = lerp_angle(visual.rotation.y, facing, minf(1.0, turn_rate * dt))
	lean.step(dt, visual)
	var was_on_floor := is_on_floor()
	var fall := -velocity.y
	if is_on_floor():
		if controllable and Input.is_action_pressed("jump"):
			velocity.y = jump_velocity
			jumped.emit()
	else:
		velocity.y -= gravity * dt
	move_and_slide()
	if _agent.is_valid():
		NavigationServer3D.agent_set_position(_agent, global_position)
		NavigationServer3D.agent_set_velocity(_agent, Vector3(velocity.x, 0.0, velocity.z))
	if is_on_floor() and not was_on_floor and fall > 1.0:
		landed.emit(fall)
	invulnerable = maxf(0.0, invulnerable - dt)
	visual.visible = invulnerable <= 0.0 or int(invulnerable * 10.0) % 2 == 0

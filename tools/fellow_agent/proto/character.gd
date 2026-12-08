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

@export var speed := 4.6 ## m/s walking
@export var sprint_speed := 7.5 ## m/s with sprint held
@export var jump_velocity := 8.2 ## m/s up
@export var gravity := 21.0 ## m/s² (more than the world's 9.8: a game's jump feels better short)
@export var acceleration := 14.0 ## how fast it reaches its speed on the ground (1/s)
@export var air_acceleration := 4.0 ## and in the air
@export var turn_rate := 12.0 ## how fast `visual` turns (1/s)

var controllable := true ## reads the actions; false: no input (game.gd: outside play)
var camera: Node3D ## movement relative to its `yaw` (FollowCamera) or its view; none: -Z forward
var visual: Node3D ## the character's looks, turned the way it moves ("Visual")
var speed_scale := 1.0 ## the game's slowing (water, mud) or haste
var invulnerable := 0.0 ## seconds left after hit(): `visual` blinks, hit() does nothing
var facing := 0.0 ## the way it last moved (a yaw: atan2(x, z))
var moving := Vector2.ZERO ## the input this frame (x right, y forward), for the game's animation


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


## Puts it at `pos` (its feet), still.
func place(pos: Vector3) -> void:
	if is_inside_tree():
		global_position = pos
	else:
		position = pos
	velocity = Vector3.ZERO
	invulnerable = 0.0


## Knocked away from `from` (and up), then safe for `seconds`. False (nothing happens) while still safe.
func hit(from: Vector3, strength := 9.0, lift := 5.0, seconds := 2.0) -> bool:
	if invulnerable > 0.0:
		return false
	invulnerable = seconds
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
	if is_on_floor():
		if controllable and Input.is_action_pressed("jump"):
			velocity.y = jump_velocity
	else:
		velocity.y -= gravity * dt
	move_and_slide()
	invulnerable = maxf(0.0, invulnerable - dt)
	visual.visible = invulnerable <= 0.0 or int(invulnerable * 10.0) % 2 == 0

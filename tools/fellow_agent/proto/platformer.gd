extends CharacterBody2D
## The prototyping kit's platformer character (milestone 349): runs with move_left / move_right, jumps with jump (or
## move_forward: W, Up) — a press up to `buffer` s before landing still jumps, a jump up to `coyote` s after running off
## a ledge too, and letting go while rising cuts the jump short (a hop). Its origin is its feet; `visual` holds its
## looks (P2.figure() by default), turned the way it faces and squashed as it jumps and lands.
##
##     var pl := P2.Platformer.new()
##     add_child(pl)
##     pl.place(P2.feet(level, "P"))
##     ...in _play(): if hazard.overlaps_body(pl) and pl.hit(hazard.global_position): hearts -= 1
##
## game.gd turns `controllable` off outside play. hit(from) knocks it away from `from` and leaves it safe (blinking)
## for `safe_time`; bounce() after a stomp. Signals: jumped, landed(speed) (px/s down as it touched the ground).

signal jumped
signal landed(speed: float)

@export var speed := 230.0 ## px/s running
@export var accel := 2000.0 ## px/s² on the ground towards `speed`
@export var friction := 2400.0 ## px/s² on the ground with nothing pressed
@export var air_accel := 1300.0 ## px/s² in the air
@export var jump_speed := 610.0 ## px/s up as it jumps (about 3.6 tiles of 32 px high)
@export var gravity_up := 1500.0 ## px/s² while rising
@export var gravity_down := 2300.0 ## px/s² while falling (a jump falls faster than it rises)
@export var max_fall := 900.0 ## px/s
@export var coyote := 0.1 ## s after leaving a ledge that a jump still works
@export var buffer := 0.12 ## s before landing that a press still jumps
@export var jump_cut := 0.45 ## the rising speed kept when the jump is let go early
@export var safe_time := 1.5 ## s blinking and safe after a hit

var controllable := true
var visual: Node2D
var facing := 1.0 ## 1 right, -1 left
var invulnerable := 0.0

var _since_floor := 0.0
var _since_press := 1.0
var _rising_jump := false
var _squash := Vector2.ONE


func _init(color := Color(0.25, 0.5, 0.95), size := Vector2(22, 30)) -> void:
	name = "Player"
	collision_layer = 1 << 1 # P2.LAYER_PLAYER
	collision_mask = 1 # P2.LAYER_WORLD
	floor_snap_length = 6.0
	var cs := CollisionShape2D.new()
	var cap := CapsuleShape2D.new()
	cap.radius = size.x * 0.5
	cap.height = size.y
	cs.shape = cap
	cs.position.y = -size.y * 0.5
	add_child(cs)
	visual = Node2D.new()
	visual.name = "Visual"
	add_child(visual)
	# proto2d.gd preloads this script: loaded at run time, not preloaded (no cycle).
	load((get_script() as Script).resource_path.get_base_dir().path_join("proto2d.gd")).figure(visual, color, size + Vector2(2, 2))


## Puts it at `pos` (its feet), still, not blinking.
func place(pos: Vector2) -> void:
	position = pos
	velocity = Vector2.ZERO
	invulnerable = 0.0
	_since_floor = 0.0
	_since_press = 1.0


## Knocked away from `from` and safe for `safe_time`; false (nothing happens) while still safe.
func hit(from: Vector2) -> bool:
	if invulnerable > 0.0:
		return false
	var away := signf(global_position.x - from.x)
	velocity = Vector2((away if away != 0.0 else -facing) * 280.0, -420.0)
	invulnerable = safe_time
	_rising_jump = false
	return true


## Up again after landing on an enemy (`strength` of a jump; held jump goes higher, as a jump does).
func bounce(strength := 0.75) -> void:
	velocity.y = -jump_speed * strength
	_rising_jump = true


func _pressed() -> bool:
	return controllable and (Input.is_action_just_pressed("jump") or Input.is_action_just_pressed("move_forward"))


func _held() -> bool:
	return controllable and (Input.is_action_pressed("jump") or Input.is_action_pressed("move_forward"))


func _physics_process(dt: float) -> void:
	var dir := Input.get_axis("move_left", "move_right") if controllable else 0.0
	_since_floor = 0.0 if is_on_floor() else _since_floor + dt
	_since_press += dt
	if _pressed():
		_since_press = 0.0
	var a := (accel if dir != 0.0 else friction) if is_on_floor() else air_accel
	velocity.x = move_toward(velocity.x, dir * speed, a * dt)
	if _since_press <= buffer and _since_floor <= coyote:
		velocity.y = -jump_speed
		_since_press = buffer + 1.0
		_since_floor = coyote + 1.0
		_rising_jump = true
		_squash = Vector2(0.75, 1.3)
		jumped.emit()
	if _rising_jump and velocity.y < 0.0 and not _held():
		velocity.y *= jump_cut
		_rising_jump = false
	if velocity.y >= 0.0:
		_rising_jump = false
	velocity.y = minf(velocity.y + (gravity_up if velocity.y < 0.0 else gravity_down) * dt, max_fall)
	var fall := velocity.y
	var was_on_floor := is_on_floor()
	move_and_slide()
	if is_on_floor() and not was_on_floor and fall > 250.0:
		_squash = Vector2(1.25, 0.8)
		landed.emit(fall)
	if dir != 0.0:
		facing = signf(dir)
	_squash = _squash.lerp(Vector2.ONE, minf(1.0, 12.0 * dt))
	visual.scale = Vector2(facing * _squash.x, _squash.y)
	if invulnerable > 0.0:
		invulnerable -= dt
		visual.visible = invulnerable <= 0.0 or fmod(invulnerable, 0.16) > 0.08
	else:
		visual.visible = true

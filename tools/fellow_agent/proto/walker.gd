extends CharacterBody2D
## The prototyping kit's walking enemy (milestone 349): walks at `speed`, turning at walls and (with `turn_at_ledges`)
## at the edge of what it walks on. The player passes through it (other physics layers); meet(player) says what their
## touching means: "stomp" — the player came down on its top: it is squashed and gone (died), the player should
## bounce() — or "hurt" — touched otherwise: the game calls the player's hit() — or "" (apart, or already stomped).
##
##     var w := P2.Walker.new()
##     add_child(w)
##     w.place(P2.feet(level, "E", 0))
##     ...in _play(): match w.meet(player):
##             "stomp": player.bounce()
##             "hurt": if player.hit(w.global_position): hearts -= 1
##
## Its origin is its feet; `visual` holds its looks (a red figure by default), turned the way it walks.

signal died

@export var speed := 70.0 ## px/s
@export var gravity := 1800.0 ## px/s²
@export var turn_at_ledges := true ## false: walks off ledges (and falls)

var visual: Node2D
var direction := -1.0 ## -1 left, 1 right
var alive := true
var home := Vector2.ZERO ## where place() put it (restart: place(home))
var size := Vector2(26, 22)

var _ledge: RayCast2D
var _shape: CollisionShape2D


func _init(color := Color(0.85, 0.25, 0.22), body := Vector2(26, 22)) -> void:
	name = "Walker"
	size = body
	collision_layer = 1 << 2 # P2.LAYER_ENEMY
	collision_mask = 1 # P2.LAYER_WORLD
	floor_snap_length = 6.0
	_shape = CollisionShape2D.new()
	var r := RectangleShape2D.new()
	r.size = size - Vector2(2, 0)
	_shape.shape = r
	_shape.position.y = -size.y * 0.5
	add_child(_shape)
	_ledge = RayCast2D.new()
	_ledge.collision_mask = 1
	_ledge.target_position = Vector2(0, 14)
	add_child(_ledge)
	visual = Node2D.new()
	visual.name = "Visual"
	add_child(visual)
	load((get_script() as Script).resource_path.get_base_dir().path_join("proto2d.gd")).figure(visual, color, size)


## Puts it at `pos` (its feet), alive, walking left; `home` = pos.
func place(pos: Vector2) -> void:
	position = pos
	home = pos
	velocity = Vector2.ZERO
	direction = -1.0
	alive = true
	visible = true
	visual.scale = Vector2.ONE
	_shape.set_deferred("disabled", false)
	set_physics_process(true)


## "stomp", "hurt" or "": what `player` (a CharacterBody2D, its origin at its feet, `body_height` px tall) touching it
## means now. A stomp squashes it.
func meet(player: CharacterBody2D, body_height := 30.0) -> String:
	if not alive:
		return ""
	var d := player.global_position - global_position
	var overlap_x := absf(d.x) < size.x * 0.5 + 9.0
	var overlap_y := player.global_position.y > global_position.y - size.y - 2.0 and player.global_position.y - body_height < global_position.y
	if not (overlap_x and overlap_y):
		return ""
	if player.velocity.y > 0.0 and player.global_position.y < global_position.y - size.y * 0.45:
		stomp()
		return "stomp"
	return "hurt"


## Squashed flat and gone (after 0.4 s); died.
func stomp() -> void:
	alive = false
	set_physics_process(false)
	_shape.set_deferred("disabled", true)
	var t := create_tween()
	t.tween_property(visual, "scale", Vector2(1.3, 0.25), 0.08)
	t.tween_interval(0.3)
	t.tween_callback(func(): visible = false)
	died.emit()


func _physics_process(dt: float) -> void:
	velocity.x = direction * speed
	velocity.y = 0.0 if is_on_floor() else minf(velocity.y + gravity * dt, 900.0)
	move_and_slide()
	_ledge.position = Vector2(direction * (size.x * 0.5 + 2.0), -4.0)
	_ledge.force_raycast_update() # where it is now (the ray's own update comes after this in the frame)
	if is_on_wall() or (turn_at_ledges and is_on_floor() and not _ledge.is_colliding()):
		direction = -direction
		_ledge.position.x = direction * (size.x * 0.5 + 2.0)
	visual.scale.x = direction * absf(visual.scale.x)

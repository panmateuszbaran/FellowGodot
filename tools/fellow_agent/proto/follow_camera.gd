extends Camera3D
## The prototyping kit's third-person camera (milestone 342): behind and above `target` at `yaw`, turned with the
## cam_left / cam_right actions (Q / E, the right stick), looking at the target's head; pulled in front of whatever is
## between them (a sphere cast against the world's layer and P.LAYER_CAMERA: a wall, a hill, a tree's crown), quickly
## in, slowly back out. On a window taller than wide it stands further back.
##
##     cam = P.FollowCamera.new()
##     cam.target = player
##     add_child(cam)
##     player.camera = cam          # the character walks relative to the camera's yaw
##
## game.gd turns `controllable` off outside play (then it turns by `idle_spin`) and calls snap() on a reset.

const LAYER_WORLD := 1
const LAYER_CAMERA := 1 << 19

@export var target: Node3D
@export var distance := 9.0 ## m behind the target
@export var height := 4.6 ## m above its feet (at the full distance; less when pulled in)
@export var look_height := 1.2 ## the point looked at, above the target's origin
@export var portrait_scale := 1.3 ## distance and height on a window taller than wide
@export var turn_speed := 1.8 ## rad/s with cam_left / cam_right
@export var idle_spin := 0.12 ## rad/s while not controllable (a title screen's slow turn)
@export var smoothing := 6.0 ## how fast it follows (1/s)
@export var radius := 0.3 ## the camera's sphere in the cast
@export_flags_3d_physics var collision_mask := LAYER_WORLD | LAYER_CAMERA
@export var chase := false ## swings round behind the target's back (its +Z: a car, milestone 360); Q / E still turn it
@export var chase_rate := 2.5 ## how fast it swings behind (1/s)

var yaw := 0.6 ## where it stands round the target: 0 is +Z of it (it looks towards -Z)
var controllable := true

var _sphere := SphereShape3D.new()


func _init() -> void:
	name = "Camera"
	fov = 55.0
	far = 600.0


## A top-down view (milestone 345): from `pitch` degrees above the horizon, `dist` m from the target with a narrow field
## of view (`view` m of ground across the window's height, walls standing nearly upright), nothing pulling it in (it
## looks over the walls); still turned with Q / E. Returns the camera.
##     cam = P.FollowCamera.new().top_down()
func top_down(pitch := 60.0, dist := 34.0, view := 22.0) -> Camera3D:
	distance = dist * cos(deg_to_rad(pitch))
	height = dist * sin(deg_to_rad(pitch))
	look_height = 0.6
	collision_mask = 0
	fov = rad_to_deg(2.0 * atan(view * 0.5 / dist))
	idle_spin = 0.05
	return self


## Straight to where it should be (after the target moved far: a reset, a teleport).
func snap() -> void:
	if target != null and is_inside_tree():
		if chase:
			var back := target.global_basis.z
			yaw = atan2(back.x, back.z)
		global_position = _wanted()
		_look()


func _physics_process(dt: float) -> void:
	if target == null:
		return
	if controllable:
		yaw += (Input.get_action_strength("cam_left") - Input.get_action_strength("cam_right")) * turn_speed * dt
		if chase:
			var back := target.global_basis.z
			if Vector2(back.x, back.z).length() > 0.1:
				yaw = lerp_angle(yaw, atan2(back.x, back.z), 1.0 - exp(-dt * chase_rate))
	else:
		yaw += idle_spin * dt
	var want := _wanted()
	var pivot := _pivot()
	var closer := want.distance_to(pivot) < global_position.distance_to(pivot) - 0.1
	global_position = global_position.lerp(want, 1.0 - exp(-dt * smoothing * (4.0 if closer else 1.0)))
	_look()


func _pivot() -> Vector3:
	return target.global_position + Vector3(0, look_height, 0)


func _wanted() -> Vector3:
	var size := get_viewport().get_visible_rect().size
	var k := portrait_scale if size.y > size.x else 1.0
	var pivot := _pivot()
	var want := target.global_position + Vector3(sin(yaw), 0, cos(yaw)) * distance * k + Vector3.UP * height * k
	_sphere.radius = radius
	var q := PhysicsShapeQueryParameters3D.new()
	q.shape = _sphere
	q.transform = Transform3D(Basis(), pivot)
	q.collision_mask = collision_mask
	if target is CollisionObject3D:
		q.exclude = [(target as CollisionObject3D).get_rid()]
	if collision_mask == 0:
		return want # nothing to keep out of (top_down())
	var space := get_world_3d().direct_space_state
	if not space.intersect_shape(q, 1).is_empty():
		return want # the head itself in something: nothing to pull in front of
	q.motion = want - pivot
	var safe := space.cast_motion(q)
	if safe.size() == 2 and safe[0] < 1.0:
		want = pivot.lerp(want, safe[0])
	return want


func _look() -> void:
	var p := _pivot()
	if global_position.distance_to(p) > 0.01:
		look_at(p, Vector3.UP)

extends Camera3D
## The prototyping kit's first-person camera (milestone 345): at `target`'s eyes, turned by the mouse (captured while
## controllable; a click captures it again) and by cam_left / cam_right / cam_up / cam_down (Q / E, the right stick).
## The kit's character walks the way it looks (it reads `yaw`, as from the follow camera). The target's own looks
## (its `visual`) are hidden from this camera only: they still cast their shadow, and other cameras see them.
##
##     fp = P.FirstPersonCamera.new()
##     fp.target = player
##     add_child(fp)
##     use_camera(fp)            # game.gd: current, the player walks by it, the old camera's yaw kept
##
## game.gd turns `controllable` off outside play (the mouse released) and calls snap() on a reset.

const LAYER_SELF := 1 << 18 ## layer 19: the target's looks, which this camera does not draw

@export var target: Node3D
@export var eye_height := 1.6 ## m above the target's origin (its feet)
@export var mouse_sensitivity := 0.0025 ## rad per pixel
@export var turn_speed := 2.4 ## rad/s with the actions (keys, the right stick)
@export var pitch_limit := 80.0 ## degrees up and down
@export var capture_mouse := true ## the mouse captured while controllable (released outside play)

var yaw := 0.0 ## 0 looks towards -Z (the follow camera's convention: the character's forward)
var pitch := 0.0 ## radians, up positive
var _step := 0.0 ## a step up or down the target took, eased out (FellowEngine's get_last_step())

var controllable := true:
	set(v):
		controllable = v
		_capture()


func _init() -> void:
	name = "FirstPersonCamera"
	fov = 75.0
	near = 0.05
	far = 600.0
	cull_mask &= ~LAYER_SELF


func _ready() -> void:
	_hide_target()
	_capture()


## To the target's eyes now (after it moved far: a reset, a teleport); the looks hidden again (new ones under `visual`).
func snap() -> void:
	_hide_target()
	if target != null and is_inside_tree():
		global_position = _eyes()
	rotation = Vector3(pitch, yaw, 0.0)


func _eyes() -> Vector3:
	return target.global_position + Vector3.UP * eye_height


func _hide_target() -> void:
	var looks: Node = target.get("visual") if target != null and "visual" in target else null
	if looks == null:
		return
	var stack: Array[Node] = [looks]
	while not stack.is_empty():
		var n: Node = stack.pop_back()
		if n is VisualInstance3D:
			(n as VisualInstance3D).layers = LAYER_SELF
		stack.append_array(n.get_children())


func _capture() -> void:
	if not capture_mouse or not is_inside_tree() or not current:
		return
	var want := Input.MOUSE_MODE_CAPTURED if controllable else Input.MOUSE_MODE_VISIBLE
	if Input.mouse_mode != want:
		Input.mouse_mode = want


func _unhandled_input(e: InputEvent) -> void:
	if not controllable or not current:
		return
	if e is InputEventMouseMotion:
		var m := e as InputEventMouseMotion
		yaw -= m.relative.x * mouse_sensitivity
		pitch = clampf(pitch - m.relative.y * mouse_sensitivity, -deg_to_rad(pitch_limit), deg_to_rad(pitch_limit))
	elif e is InputEventMouseButton and e.is_pressed() and capture_mouse and Input.mouse_mode != Input.MOUSE_MODE_CAPTURED:
		_capture()


func _physics_process(dt: float) -> void:
	if target == null:
		return
	if controllable:
		yaw += (Input.get_action_strength("cam_left") - Input.get_action_strength("cam_right")) * turn_speed * dt
		var up := Input.get_action_strength("cam_up") - Input.get_action_strength("cam_down") if InputMap.has_action("cam_up") else 0.0
		pitch = clampf(pitch + up * turn_speed * dt, -deg_to_rad(pitch_limit), deg_to_rad(pitch_limit))
	if target.has_method("get_last_step"):
		_step -= target.get_last_step()
	_step *= exp(-14.0 * dt)
	global_position = _eyes() + Vector3.UP * _step
	rotation = Vector3(pitch, yaw, 0.0)

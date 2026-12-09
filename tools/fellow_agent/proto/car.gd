extends RigidBody3D
## The prototyping kit's car (milestone 360): the script P.car() puts on the FellowVehicle3D it makes (FellowEngine's
## vehicle: an engine, an automatic gearbox, tyres that grip and slide, suspension). It drives by the actions:
## move_forward the throttle, move_back the brake (held at a standstill: reverse), move_left / move_right the steering,
## jump the handbrake. It faces -Z.
##
##     player = P.car(self, Vector3(0, 0.5, 0), Color(0.8, 0.2, 0.15))
##     cam = P.FollowCamera.new()
##     cam.target = player
##     cam.chase = true                 # swings round behind the car
##
## game.gd turns `controllable` off outside play (the car brakes to a stop). `speed_kmh()` for the HUD, `place()` to put
## it back on the road, `upright()` whether it is on its wheels.

var controllable := true ## reads the actions; false: no input, the brake on
var camera: Node3D ## (unused: a car steers by itself; kept for game.gd)
var input_scale := 1.0 ## the game's slowing (a muddy field) or haste: the throttle's share


func _physics_process(_dt: float) -> void:
	if not controllable:
		set("throttle", 0.0)
		set("brake", 1.0 if linear_velocity.length() > 0.3 else 0.0)
		set("steering", 0.0)
		set("handbrake", false)
		return
	set("throttle", Input.get_action_strength("move_forward") * input_scale)
	set("brake", Input.get_action_strength("move_back"))
	set("steering", Input.get_action_strength("move_left") - Input.get_action_strength("move_right"))
	set("handbrake", Input.is_action_pressed("jump"))


## Puts it at `pos` facing `yaw` (its -Z turned that far about up), at rest.
func place(pos: Vector3, yaw := 0.0) -> void:
	var t := Transform3D(Basis(Vector3.UP, yaw), pos)
	global_transform = t
	PhysicsServer3D.body_set_state(get_rid(), PhysicsServer3D.BODY_STATE_TRANSFORM, t)
	linear_velocity = Vector3.ZERO
	angular_velocity = Vector3.ZERO
	PhysicsServer3D.body_set_state(get_rid(), PhysicsServer3D.BODY_STATE_LINEAR_VELOCITY, Vector3.ZERO)
	PhysicsServer3D.body_set_state(get_rid(), PhysicsServer3D.BODY_STATE_ANGULAR_VELOCITY, Vector3.ZERO)


## Its speed along the road (km/h).
func speed_kmh() -> float:
	return linear_velocity.length() * 3.6


## On its wheels (its up within 60 degrees of the world's).
func upright() -> bool:
	return global_basis.y.dot(Vector3.UP) > 0.5


## Where it faces, on the ground plane (a yaw: atan2(-forward.x, -forward.z), as place() takes it).
func heading() -> float:
	var f := -global_basis.z
	return atan2(-f.x, -f.z)

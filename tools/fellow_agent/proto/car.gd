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
##
## Milestone 362: with a `route` (a P.path()'s frames) it knows how far round it has gone (`progress()`: `laps` past the
## route's first frame and a share of the next), and with `autopilot` it drives itself — an opponent, traffic: it aims
## at the road `look_ahead` metres on, `lane` metres right of its middle, at the speed the bend ahead allows (`grip`, m/s²
## across) up to `top_speed`, braking in time. The game turns an opponent's `controllable` on and off (game.gd does it
## only for `player`).

var controllable := true ## reads the actions (or drives itself along `route`); false: no input, the brake on
var camera: Node3D ## (unused: a car steers by itself; kept for game.gd)
var input_scale := 1.0 ## the game's slowing (a muddy field) or haste: the throttle's share
var route: Array = [] ## a P.path()'s frames it goes round (milestone 362): progress(), and the way for `autopilot`
var autopilot := false ## drives itself along `route` instead of reading the actions
var laps := 0 ## times past the route's first frame (the game sets it back to 0 for a race)
var lane := 0.0 ## m right of the route's middle
var top_speed := 90.0 ## km/h, driving itself
var grip := 7.0 ## m/s² across it takes a bend at, driving itself (a cautious driver less)
var look_ahead := 12.0 ## m: where on the route it aims
var _near := -1 ## the route's frame it is nearest


func _physics_process(_dt: float) -> void:
	if not controllable:
		set("throttle", 0.0)
		set("brake", 1.0 if linear_velocity.length() > 0.3 else 0.0)
		set("steering", 0.0)
		set("handbrake", false)
		return
	if not route.is_empty():
		_track()
	if autopilot and not route.is_empty():
		_drive()
		return
	set("throttle", Input.get_action_strength("move_forward") * input_scale)
	set("brake", Input.get_action_strength("move_back"))
	set("steering", Input.get_action_strength("move_left") - Input.get_action_strength("move_right"))
	set("handbrake", Input.is_action_pressed("jump"))


# The route's frame nearest (searched near the last one; all of them after place()), and a lap past its first frame.
func _track() -> void:
	var n := route.size()
	var p := global_position
	if _near < 0:
		var bd := INF
		for k in n:
			var d := p.distance_squared_to((route[k] as Transform3D).origin)
			if d < bd:
				bd = d
				_near = k
	else:
		var best := _near
		var bd := p.distance_squared_to((route[_near] as Transform3D).origin)
		for o in range(-6, 13):
			var k := (_near + o + n) % n
			var d := p.distance_squared_to((route[k] as Transform3D).origin)
			if d < bd:
				bd = d
				best = k
		if best < _near - n / 2:
			laps += 1
		elif best > _near + n / 2:
			laps -= 1
		_near = best


# Driving itself: the point `look_ahead` on, the speed the sharpest turn of the road over the next 30 m allows.
func _drive() -> void:
	var n := route.size()
	var p := global_position
	var step: float = maxf((route[1] as Transform3D).origin.distance_to((route[0] as Transform3D).origin), 0.1)
	var ahead: Transform3D = route[(_near + maxi(1, int(look_ahead / step))) % n]
	var aim := ahead.origin + ahead.basis.x * lane - p
	aim.y = 0.0
	var fwd := -global_basis.z
	fwd.y = 0.0
	set("steering", clampf(fwd.signed_angle_to(aim, Vector3.UP) * 2.0, -1.0, 1.0))
	var turn := 0.0
	for k in range(1, maxi(2, int(30.0 / step))):
		var a: Vector3 = -(route[(_near + k - 1) % n] as Transform3D).basis.z
		var b: Vector3 = -(route[(_near + k) % n] as Transform3D).basis.z
		turn = maxf(turn, absf(a.signed_angle_to(b, Vector3.UP)))
	var allowed := minf(sqrt(grip * step / maxf(turn, 0.001)) * 3.6, top_speed)
	var v := speed_kmh()
	set("throttle", 1.0 if v < allowed else 0.0)
	set("brake", 1.0 if v > allowed + 8.0 else 0.0)
	set("handbrake", false)


## How far round the route it has gone: `laps` and the share of the next (its nearest frame's place).
func progress() -> float:
	return laps + maxf(_near, 0) / float(maxi(route.size(), 1))


## Puts it at `pos` facing `yaw` (its -Z turned that far about up), at rest.
func place(pos: Vector3, yaw := 0.0) -> void:
	var t := Transform3D(Basis(Vector3.UP, yaw), pos)
	global_transform = t
	PhysicsServer3D.body_set_state(get_rid(), PhysicsServer3D.BODY_STATE_TRANSFORM, t)
	linear_velocity = Vector3.ZERO
	angular_velocity = Vector3.ZERO
	PhysicsServer3D.body_set_state(get_rid(), PhysicsServer3D.BODY_STATE_LINEAR_VELOCITY, Vector3.ZERO)
	PhysicsServer3D.body_set_state(get_rid(), PhysicsServer3D.BODY_STATE_ANGULAR_VELOCITY, Vector3.ZERO)
	_near = -1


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

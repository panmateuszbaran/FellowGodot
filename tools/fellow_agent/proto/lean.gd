extends RefCounted
## The prototyping kit's stagger (milestone 361): a body's looks (`visual`) tilted about its feet by the pushes
## FellowEngine's CharacterBody3D tells of (its `pushed` signal: a boulder's knock, a shove), the top moving the way the
## push went, springing back upright (1.5 Hz, half damped: a boulder's knock is upright again within a second and a half). A push's speed
## (its momentum over the body's mass) turns into a tilting speed as a body toppling about its feet with its centre 0.9 m
## up would take it; a steady shove leans it over a little for as long as it lasts. At most 35 degrees.

const SPRING := 88.8 ## (2π × 1.5 Hz)²
const DAMP := 9.4 ## 2 × 0.5 × 2π × 1.5
const MOST := 0.6 ## rad
const HEIGHT := 0.9 ## m: the centre a push tilts about the feet

var tilt := Vector3.ZERO ## the looks' tilt now: a rotation vector (world: axis × radians)
var most := 0.0 ## the largest tilt so far (degrees; set it back to 0 to measure again)
var _spin := Vector3.ZERO


## A push of `impulse` (kg·m/s) on a body of `mass` kg, `scale` its share (the body's `stagger`).
func push(impulse: Vector3, mass: float, scale := 1.0) -> void:
	var j := Vector3(impulse.x, 0.0, impulse.z)
	if scale <= 0.0 or j.length() < 0.5:
		return
	_spin += Vector3.UP.cross(j) / (maxf(mass, 1.0) * HEIGHT) * scale


## A physics step: the spring, then `visual` tilted (its yaw kept: the tilt in its own turned frame, YXZ).
func step(dt: float, visual: Node3D) -> void:
	if tilt == Vector3.ZERO and _spin == Vector3.ZERO:
		return
	_spin += (-SPRING * tilt - DAMP * _spin) * dt
	tilt += _spin * dt
	if tilt.length() > MOST:
		tilt = tilt.normalized() * MOST
		_spin = Vector3.ZERO
	if tilt.length() < 0.002 and _spin.length() < 0.01: # (a tenth of a degree: upright)
		tilt = Vector3.ZERO
		_spin = Vector3.ZERO
	most = maxf(most, rad_to_deg(tilt.length()))
	var local := tilt.rotated(Vector3.UP, -visual.rotation.y)
	visual.rotation.x = local.x
	visual.rotation.z = local.z


## The tilt now (degrees).
func degrees() -> float:
	return rad_to_deg(tilt.length())

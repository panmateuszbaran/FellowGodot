# 0517 — The kit drives

Status: **KEEP** (tools) · Branch `fellow/geometry` · `tools/fellow_agent/proto/` (`proto.gd`'s `car()`, `path()`,
`road()`; `car.gd`; `follow_camera.gd`'s `chase`), `tools/fellow_agent/proto_racing/` · Check: `selftest.py`, the
racing example's `play` steps (a lap driven through the gates by the movement actions)

## Problem

The prototyping kit (decision 0499) made games about people walking: a character, enemies, a crowd, boulders. FellowEngine
has a vehicle — an engine with a torque curve, an automatic gearbox, tyres that grip and slide, suspension, skid marks,
smoke and sound (decisions 0185, 0274-0275) — but a prototype with a car had to build it from the editor's preset by
hand, write its controller and a camera that follows a car, and lay a road: the kit's games were all on foot.

## Change

* `P.car(parent, position, color, yaw)`: a FellowVehicle3D as the editor's *Add Car* makes it (1 400 kg, rear-driven,
  the assists on; a box body, a cabin, bumpers, four wheels on their suspension, `FellowVehicleEffects3D`), with the
  script `car.gd`: move_forward the throttle, move_back the brake (held at a standstill: reverse, the gearbox's own
  rule), move_left / move_right the steering, jump the handbrake; outside play (`controllable` off: game.gd) it brakes
  to a stop. `place(pos, yaw)`, `speed_kmh()`, `upright()`, `heading()`. Null, with an error, without FellowEngine.
* `P.path(points, step, closed)`: a smooth path through points (Catmull-Rom), a frame every `step` metres (its -Z along
  the path, its X to the right): for a road, barriers beside it and checkpoints on it.
* `P.road(parent, frames, width)`: a strip along a path's frames with a dashed centre line (no collider: it lies on the
  ground's).
* `P.FollowCamera.chase`: the camera swings round behind the target's back (and snaps there at a reset); Q / E still
  turn it.
* `proto_racing/` (109 lines): a 390 m loop of road between tyre walls, six gates lit in turn, three laps against the
  clock with the best lap shown, a car on its roof or stuck against the tyres put back at the last gate after two
  seconds.

## Measurements

Headless (the selftest's way), the racing example's `play` steps:

* Off the line, full throttle for 3 s: 49.5 km/h, 16.7 m, still in first gear at 5 943 rpm (it shifts up at 6 300).
* **A lap driven by the actions**: each physics frame the steps press move_left / move_right towards the road 12 m ahead
  and the throttle or the brake for the speed the bend ahead allows (7 m/s² across) — the lap in 31.7 s (44 km/h on
  average), never more than 5 m off the road's middle, never put back; every gate in turn.
* Two more laps through the gates (the car put at each), the end screen, a restart; the car turned on its roof put back
  on its wheels at the last gate.
* lavapipe, the steps with their pictures: the title, the car on the road, the end.

All 24 steps pass. The kit's other games unchanged.

## Decision

KEEP.

## Not done

* A stock-Godot fallback (`VehicleBody3D`): `P.car()` needs FellowEngine.
* Opponents: cars driven by the same simple driver as the test's lap would make a race; left to a game.

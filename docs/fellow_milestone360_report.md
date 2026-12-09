# FellowEngine — milestone 360 report (the kit drives)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0517 (tools). The cloud container; no GPU.

## What

The prototyping kit made games on foot. FellowEngine's vehicle — engine, gearbox, tyres that grip and slide,
suspension, skid marks, smoke and sound — had to be built by hand from the editor's preset, with a controller, a
camera that follows a car and a road.

* `P.car(parent, position, color, yaw)`: that car, driven by the kit's movement actions (move_forward the throttle,
  move_back the brake and reverse, move_left / move_right the steering, jump the handbrake; braked outside play).
* `P.path(points)`: a smooth loop through points, a frame every few metres; `P.road(parent, frames, width)` a road
  strip along it.
* `P.FollowCamera.chase`: the camera swings round behind a car.
* `proto_racing/` (109 lines): a 390 m loop between tyre walls, six gates lit in turn, three laps against the clock,
  a car on its roof put back.

## Measured (headless, the racing example's `play` steps)

| | |
|---|---|
| full throttle for 3 s | 49.5 km/h, 16.7 m, first gear at 5 943 rpm |
| a lap driven by the actions (aim 12 m ahead, brake for the bend ahead) | 31.7 s for 390 m, never 5 m off the road's middle, never put back |
| three laps through the gates, the end, a restart, a car on its roof | as expected |

24 steps, all passing; the pictures on lavapipe (the title, the car on the road, the end screen).

## Checks

* The toolkit's selftest: 64 checks (two new: the racing example checked and played); its first run failed only the
  check listing the kit's files (now with `car.gd` and `lean.gd`), which `init --proto` copies as expected.

## Next

Cars that drive themselves along a path (opponents, traffic).

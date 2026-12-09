# 0519 — The kit's cars drive themselves

Status: **KEEP** (tools) · Branch `fellow/geometry` · `tools/fellow_agent/proto/car.gd` (`route`, `autopilot`, `lane`,
`grip`, `top_speed`, `look_ahead`, `laps`, `progress()`), `tools/fellow_agent/proto_racing/` · Check: the racing
example's `play` steps

## Problem

Decision 0517 gave the kit a car and a racing example, but alone on the road: a race against the clock. Its test drove
a lap with a simple driver written in the test (aim at the road ahead, brake for the bend) — a driver a game wants for
its own cars: rivals, traffic, a chase.

## Change

`car.gd`: with a `route` (a `P.path()`'s frames) the car follows its place on it — the nearest frame, searched near the
last one — and counts `laps` past its first frame: `progress()` (laps and the share of the next). With `autopilot` it
drives itself instead of reading the actions, as the test's driver did: steering towards the route `look_ahead` (12 m)
on, `lane` metres right of its middle; the throttle up to the speed the sharpest turn of the next 30 m allows at `grip`
(7 m/s² across) and `top_speed` (90 km/h), braking 8 km/h over it. `place()` lets it find its place again.

`proto_racing/` (152 lines): three rivals on the grid ahead of the player (grip 6.6, 7.0, 7.4; two side by side), the
player's place in the HUD and at the end ("Finished 2nd!"; first place wins), a rival stuck or on its roof put back
on the road where it was after 2.5 s, rivals stopping after their last lap.

## Measurements

Headless, the racing example (`play` steps and a measurement of a whole race):

* The rivals alone, a lap each from the grid: 32.5, 30.2, 30.3 s, none put back, all on their wheels.
* A three-lap race of the rivals alone: 93.7, 85.7, 85.8 s; two put back on the road (they bump each other in the
  bends, as the player bumps them).
* The player's own lap (the rivals parked): as in decision 0517; the end "Finished 1st!".

The example's 29 steps pass; the picture of the start on lavapipe shows the four cars racing into the first bend.

## Decision

KEEP.

## Not done

* Overtaking: a rival behind another stays behind or bumps it (`lane` is fixed); a lane change when the car ahead is
  slower would make passes.

# 0503 — The kit's enemies find their way round walls

Status: **KEEP** (tools) · Branch `fellow/geometry` · `tools/fellow_agent/proto/` (`proto.gd`'s `navigation()`,
`enemy.gd`'s paths and states), `tools/fellow_agent/proto_arena/` (a wall, its navigation mesh, the steps that go
round it) · Check: `selftest.py` on lavapipe, the arena's `play` steps with and without navigation, a draft looked at

## Problem

Decision 0502's `P.Enemy` walked straight at its goal and slid along what it met: round a pillar, but against a wall
it stood until its stuck test gave up the chase. A game with rooms or a maze needs enemies that go round. Two faults
came out on the way: an enemy pressing against the player it reached counted as stuck and gave up after a second, and
the stuck time carried over from one state to the next (a guard that had chased gave up going home within 0.3 s).

## Change

* `P.navigation(parent, radius, height, climb, slope)`: a navigation mesh baked when it is called (at the end of
  `_setup()`) from the static colliders on the world's layer under `parent` — terrain, boxes, `solids()` — not the
  characters and not the camera-only layer; a `NavigationRegion3D` named "Navigation". Its heights default to whole
  0.25 m cells (1.75 m tall, 0.5 m steps): Godot warned of the rounding otherwise.
* `P.Enemy` with a navigation mesh in its world (`use_navigation`, on): to its goal along `NavigationServer3D`'s path,
  corner by corner, found again every 0.4 s or when the goal moved a metre; its wander points the nearest the mesh
  allows. Without a mesh, straight as before.
* Chasing, it stops within reach instead of pushing into the target; a change of state starts its stuck time and its
  path afresh.
* The arena: a 12 m wall to go round, `P.navigation(self)`; the steps put the player behind it.

## Measurements

* The arena's navigation mesh: 199 polygons, baked in 9.1-9.8 ms (headless, lavapipe's machine).
* The play steps (now 44) pass headless in 0.94-1.01 s. A guard 7 m from the player across the wall follows a path
  of more than two points and reaches him in under 5 s (a heart taken); with `use_navigation` off the same guard slid
  to the wall's end, stood, and gave up (`return`) — the step fails, so the steps tell the two apart.
* Looked at (a draft): the wall from above, the guard on its far side.

## Checks

* `selftest.py`: 57 checks, none failed (the arena's play steps with the wall), on lavapipe.
* No engine code changed: the image regression suite was not rerun.

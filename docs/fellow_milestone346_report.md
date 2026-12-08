# FellowEngine — milestone 346 report (the kit's enemies round walls)

Status: **FINAL** (2026-12-08). Branch `fellow/geometry`. Decision 0503 (tools). lavapipe in the cloud container
(2 vCPUs); no GPU.

## What

Milestone 345's enemies walked straight at their goal: round a pillar by sliding, but against a wall they stood until
they gave up. `P.navigation(parent)` now bakes a navigation mesh from the solid world the kit built (terrain, boxes,
`solids()`; not the characters, not the camera-only layer) and `P.Enemy` follows `NavigationServer3D`'s paths to the
player and back home, its wander points kept to where it can stand. Two faults found on the way are fixed: an enemy
pushing against the player it had reached counted as stuck and gave up after a second; the stuck time carried over
from chasing to going home.

## Measured

* The arena (a 12 m wall added): its navigation mesh 199 polygons, baked in 9.1-9.8 ms.
* A guard 7 m from the player across the wall reaches him along a path of more than two points in under 5 s; with
  `use_navigation` off it slides to the wall's end and gives up. The arena's 44 play steps pass headless in about 1 s.

## Checks

* `tools/fellow_agent/selftest.py`: 57 checks, none failed.
* No engine code changed: the image regression suite was not rerun.

## Next

1. A prototype shared as a link (a web export published as an artifact): Emscripten in the cloud container, a
   download of several hundred megabytes waiting for the owner's yes.
2. The RTX: milestone 344's lazy shader compile with a pool of 24 threads; the showcase's first start.

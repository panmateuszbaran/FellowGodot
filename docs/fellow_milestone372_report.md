# FellowEngine — milestone 372 report (the kit's cars leave tracks in grass)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0529 (tools). The cloud container; no GPU.

## What

The kit's grass already parted round its characters, enemies and balls, and a ball left a path lying down behind it.
The kit's car had no pusher, so it drove through the grass as if the grass were not there.

`P.car()` now puts a trampling `FellowFoliagePusher3D` at each rear wheel, named "TrackLeft" and "TrackRight" (radius
0.32 m, `trample` 1.0). The grass parts round the wheels and lies down in two tracks behind the car. The front wheels
run in the same tracks.

Two limits apply:
* trampling has no limit, so every car's tracks are pressed;
* the parting has the renderer's limit of eight pushers, the eight nearest the camera.

The racing example's four cars have eight pushers between them.

## Checks

* **A meadow driven across.** A car drove 6 m across 1 800 clumps of `P.grass`, seen from behind at 960x540. The run
  was repeated with the car's two pushers freed before the start.
  * Lavapipe: 1 961 pixels differ between the two runs, all inside the car's path, in two lines of flattened clumps
    behind the rear wheels.
  * Compatibility (llvmpipe): the same tracks.
  * No engine error on either renderer.
* **The racing example (four cars, no grass).** It was checked and played on Forward+ and Compatibility: ok, no
  problems, no engine error.
* **The agent toolkit's selftest** passes, 65 of 65.

## Files

* `tools/fellow_agent/proto/proto.gd`: `P.car()`'s pushers and its comment.
* The kit's docs: `tools/fellow_agent/README.md` and `AGENTS.project.md`.
* `docs/decisions/0529-car-tracks-in-grass.md`.

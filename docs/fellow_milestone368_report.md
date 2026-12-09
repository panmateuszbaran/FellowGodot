# FellowEngine — milestone 368 report (trampled plants on the Compatibility renderer)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0525. The cloud container; no GPU.

## What

The last part of FellowEngine's plants missing on Compatibility (the web's renderer): the paths that
`FellowFoliagePusher3D.trample` leaves in the grass. On Forward+ and Mobile a compute kernel presses each stamp into a
world-anchored texture; Compatibility has no compute. Every texel's new value depends only on its old one, so the same
code runs as a fragment shader over the whole texture, from one float texture into another, the two swapped after each
pass. The pushers' stamps are queued in `FellowCompatibilityWind` and pressed in at the scene's start; the scene shader
reads the texture through the shared wind code. The effect, and its shader, are made when a trampling pusher appears. A
GPU that cannot draw into float textures keeps the plants only pushed aside.

## Measured (llvmpipe)

A ball rolling through the meadow with `trample` 1 and a 6 s recovery:

| time | the trampled path |
|---|---|
| 2.0 s | covers the same columns as Forward+'s |
| 3.5 s | its whole path down (66-293; Forward+ 62-297) |
| 6.0 s | the oldest stretch stood up (102-291; Forward+ 89-292) |
| 10.0 s | all standing |

Without trampling the picture is identical to milestone 367's build.

## Checks

* The regression suite's `meadow` is identical on all three renderers.
* The kit's example and square play through on Compatibility, with the player trampling.

## Next

The wind is now the same on all three renderers. Next comes the gap analysis.

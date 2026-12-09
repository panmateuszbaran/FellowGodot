# FellowEngine — milestone 358 report (plants pushed aside)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0515 (a node). The cloud container; no GPU.

## What

FellowEngine's plants bend in the wind and a terrain's grass near the camera is drawn as blades, but nothing walking or
rolling through them moved them: a character waded through a meadow as a ghost, blades standing straight through its
legs and through a boulder's lower half. Vegetation near the camera was the area least worked on since milestone 293
(the gap analysis after milestone 355).

`FellowFoliagePusher3D` is a sphere the plants bend out of — the plants of the wind's materials (`fellow_wind`) and a
terrain's grass blades — with a trail behind it along which they stand up again. Each plant in it leans away from its
centre until its stem reaches the sphere's edge at the plant's heights, at most three quarters of its height, its sway
in the wind kept within the same reach. A material's plant gives way as far as it bends in the wind: trees not at all,
bushes and grass wholly. The nearest eight to the camera push; the renderer is told only when one moves, or while the
plants behind one are standing up, and nothing changes without one.

The node has a gizmo, a radius handle, an icon and *Add Foliage Pusher* in the editor's FellowEngine menu. The kit's
`P.grass()` makes grass that sways in a wind and parts round its characters: every `P.Character`, `P.Enemy` and
`P.ball()` carries a pusher, and the example game's meadow has grass.

## Measured (lavapipe)

`benchmarks/tools/lavapipe/foliage_push.gd`: a 9 m meadow of 3600 clumps of nine blades (a `fellow_wind` material,
777 600 vertices) and/or a flat terrain whose grass within 15 m is blades; balls of 0.35 m with a 0.45 m pusher, trail
0.5 s, rolling at 1.5 m/s for 2.4 s or standing; 960×540.

| | result |
|---|---|
| no pusher (wind 4 m/s, meadow and blades) | the four pictures byte for byte milestone 357's |
| pushers, no plants | the four pictures identical with and without |
| where the plants move, rolling (from above) | 0.74 m behind the ball's centre to 0.61 m before it (the trail: 0.5 s × 1.5 m/s) |
| where, half a second after it stopped | only round it (−0.70 to +0.51 m) |
| hand-overs to the renderer | one a frame while rolling, 17 after it stopped (15 of trail, 2 for the previous frame), then none |
| eight still balls, meadow: frame CPU time | 486-488 → 511-524 ms (+5-7 %); +29-35 % before the pushers' box and circles, the same picture |
| eight still balls, blades | 567-569 → 567-589 ms (0 to +4 %) |

lavapipe shades vertices on the CPU: the times bound a GPU's share rather than measure it. The RTX's is Wind Lab
`--wind_pushers=8` against 0, for the next session with the laptop.

What it looks like: without a pusher, blades stand through the ball's lower half; with one they lean out of it and its
foot is clear on the ground, the meadow's clumps part round it and stand up behind it as it rolls.

## Checks

* The regression suite: 70 of its 71 pictures identical, `gi_cover` within its declared tolerance of one level
  (identical in its other group); the new `meadow` blessed, the same in two runs; after the reach test six scenes again
  (`meadow`, `materials`, `instances`, `terrain`, `hair`, `hair_strands`) identical.
* The editor check: no failures — the gizmo, the radius handle (0.25 → 0.451 m, undone), *Add Foliage Pusher* with no
  warning, the icon (39 classes). Its 18 errors (a light function's texture at binding 65, early in the check) are
  milestone 357's build's too: not this milestone's, left for another. An idle editor with a pusher: 1 frame in 10 s,
  as an empty scene.
* The kit: the toolkit's selftest 62 of 62; the square's 36 `play` steps (everyone carries a pusher; the renderer is told
  while they walk); the example (87 lines, 12 000 clumps) played on lavapipe with its screenshots.
* The class reference against `--doctool`'s, `xmllint`, `make_rst.py --dry-run` (no warnings); `clang-format`.

## Next

1. On the RTX: the first start on a fresh driver; the pushers' cost (Wind Lab `--wind_pushers=8` against 0).
2. The editor check's light-function errors (binding 65: a texture not yet valid in its first frames).
3. A meadow trampled for minutes (a texture the pushers write, as the snow's tracks).

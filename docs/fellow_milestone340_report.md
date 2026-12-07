# FellowEngine — milestone 340 report (a room behind thin walls, lit cell by cell)

Status: **FINAL** (2026-12-07). Branch `fellow/geometry`. Decision 0497 (option). lavapipe in the cloud container (2
vCPUs), no GPU.

## What

Milestone 334's assessment left SDFGI's room lit only through a doorway (GI Rooms) 1.5 stops above the path tracer.
FellowBench's GI Rooms got `--room_wall`, which thickens the two rooms' 15 cm shell outwards: at 40 cm the room fell to
−1.26 stops — 2.8 stops of its light had come through the shell, and the light through the doorway itself falls
short.

Where a screen gather's ray ends in SDFGI's field it takes the cells' light and their six faces' weights, each read
through the hardware's trilinear filter and then multiplied. Read apart, a wall's sunlit outside cell gives its light
and the dark inside cell beside it its weights (all on the inside face): the sun on the inside. `sdfgi/hit_light_per_cell`
lights the hit from the eight cells around it, each its own light towards the face the ray sees, then interpolates.

## Measured

Against sixteen path-traced bounces on lavapipe, bias / error in stops, with decisions 0480 and 0483 and the bounce
feedback 1.0 (the showcase's settings):

| | before | per cell |
|---|---|---|
| GI Rooms, the room lit through a doorway | +1.52 / 1.59 | +0.35 / 0.52 |
| GI Rooms, the lit room | +0.29 / 0.35 | +0.09 / 0.29 |
| GI Rooms (mean error) | 0.80 | 0.43 |
| GI Lab (mean error) | 0.15 | 0.13 |
| GI Arcade (mean error) | 0.27 | 0.28 |

## Checks

* The image regression suite with the editor build and the release template (the setting off): 71 of 71 as their
  goldens, the template's pictures as the editor's (37 min on lavapipe).

## The light through the doorway: the first bounce already short

The first bounce alone (`sdfgi_bounce_feedback` 0, per cell) against the path tracer's one bounce
(`raytracing_gi_reference` 1, session gi329_fb0's), bias / error in stops:

| | the shell 15 cm | 40 cm |
|---|---|---|
| the room lit through a doorway | −0.51 / 0.72 | −1.03 / 1.16 |
| the lit room | +0.16 / 0.31 | −0.30 / 0.41 |

Without leaks both rooms' first bounce falls short — the lit room's too, whose light comes from the sun's patch on its
floor through the window. The light SDFGI's cells hold where the sun falls through an opening of a few cells (their
direct light, shadowed cell by cell) is the next suspect, before the bounces after it.

Tried (not kept, the code on `wip/m341`): SDFGI's direct light pass dims a cell's light by the nearest its shadow ray
passes to a surface — suspected of dimming the sun's patch by the cell's own floor. It does not: that factor applies only
to a ray that hits (a shadowed cell, which gets no light anyway). Counting it only past the ray's first two cells, or not
at all, gave pictures bit for bit the same.

## Next

1. The first bounce in a room lit through a window (the shell 40 cm: −0.30 stops, the doorway room behind it −1.03),
   which the open views do not show (GI Lab outside: 0.00): the gather's rays in a small room (their surface bias
   near the floor and walls, the screen probes' spacing) before the cells' light.
2. On the RTX: the option's cost and the showcase's osteria against the path tracer, before the showcase uses it.
3. SDFGI's own probes' rays (without the screen gather) lit the same way.

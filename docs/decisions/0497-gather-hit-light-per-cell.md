# 0497 — A screen gather's hit lit cell by cell (walls thinner than two cells)

Status: **KEEP as an option** (`rendering/fellow/sdfgi/hit_light_per_cell`, off: as before) · Branch `fellow/geometry` ·
Code: `shaders/effects/fellow_sdf_gather.glsl` (`cell_light_toward()`, `trace()`, `voxel_light_at()`),
`forward_clustered/render_forward_clustered.cpp`, `servers/rendering/fellow_settings.cpp` · Check: GI Rooms, GI Lab and
GI Arcade against the path tracer on lavapipe; GI Rooms' new `--room_wall`; the image regression suite

## Problem

After decisions 0480 and 0483 (with the bounce feedback 1.0: "the three together"), GI Rooms' room lit only through a
doorway was still +1.52 stops above the path tracer. Its exterior walls and ceiling are 15 cm, the partition 10 cm,
SDFGI's first cascade's cells 20 cm. With the shell thickened outwards to 40 cm (`--room_wall=0.4`, the inside the
same), the room was −1.26 stops: 2.8 stops of its light came through the 15 cm shell, and without it the light
through the doorway falls short.

A screen gather's ray that ends in the distance field takes the light of SDFGI's cells there: their light (one colour
a cell) and the weights of its six faces, each read through the hardware's trilinear filter, multiplied. Interpolated
apart, a wall's sunlit outside cell gives its light, and the inside cell beside it — dark, all of its little light on
the inside face — gives its weights: the product is the outside's sun on the inside face. Decision 0483 chose which face
a ray sees; the faces themselves were mixed across the wall.

## Change

`sdfgi/hit_light_per_cell`: the hit's light from the eight cells around it, each its own light towards the face the ray
sees (its light times its weight for that face), interpolated trilinearly — for the gather's rays that end in the field
(`trace()`) and those that end on screen (`voxel_light_at()`). Eight texel reads of each of the three textures instead
of one filtered read. SDFGI's own probes' rays (without the screen gather) are not changed.

## Measurements

Lavapipe, 320 × 180, against sixteen path-traced bounces, bias / error in stops, every arm with `bounce_probe_visibility`,
`hit_face` 1 and the bounce feedback 1.0:

| | as before | **per cell** | the shell 40 cm (as before) |
|---|---|---|---|
| GI Rooms, the room lit through a doorway | +1.52 / 1.59 | **+0.35 / 0.52** | −1.26 / 1.37 |
| the lit room | +0.29 / 0.35 | **+0.09 / 0.29** | −0.12 / 0.33 |
| the corridor | −0.37 / 0.47 | −0.37 / 0.47 | −0.40 / 0.50 |
| GI Rooms (three views, mean error) | 0.80 | **0.43** | 0.73 |
| GI Lab, the room | +0.17 / 0.20 | +0.12 / 0.18 | |
| the dark room | +0.17 / 0.23 | +0.13 / 0.20 | |
| outside | +0.00 / 0.02 | +0.00 / 0.02 | |
| GI Lab (mean error) | 0.15 | 0.13 | |
| GI Arcade, the gallery under the awnings | −0.37 / 0.43 | −0.38 / 0.44 | |
| the shutter's shade | −0.53 / 0.54 | −0.56 / 0.56 | |
| along the street; the tree | −0.02 / 0.05 | −0.02 / 0.05 | |
| GI Arcade (mean error) | 0.27 | 0.28 | |

The doorway room's error a third, GI Rooms' mean error halved, GI Lab's rooms a little nearer; the arcade's shade 0.01-0.03
stops darker (its deficit, decision 0483's, a little more exposed). The doorway room per cell does not fall to the
thick shell's −1.26: the shell's cells still mix within a cell, and the doorway's light is not yet enough
(next: what the light through a doorway lacks).

* The image regression suite with the editor build and the release template (the setting off): 71 of 71 as their
  goldens, the template's pictures as the editor's.
* GPU time: eight texel reads of three 3D textures for each ray that ends in the field, against three filtered reads
  — not measured (no GPU).

## Decision

KEEP as an option, off by default (SDFGI's scenes as before). With the screen gather and the other three
(`sdfgi/bounce_probe_visibility`, `sdfgi/hit_face` 1, the Environment's `sdfgi_bounce_feedback` 1.0) for interiors with
walls thinner than two cells. The showcase: on the RTX first (its cost, and the osteria against the path tracer).

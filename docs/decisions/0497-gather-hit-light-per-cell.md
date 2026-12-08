# 0497 — A screen gather's hit lit cell by cell (walls thinner than two cells)

Status: **KEEP as an option** (`rendering/fellow/sdfgi/hit_light_per_cell`, off: as before; the showcase on from
milestone 342, after the RTX's measurements below) · Branch `fellow/geometry` ·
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
  — not measured here (no GPU); on the RTX below.

### On the RTX (milestone 342, jobs m342a and m342b)

The release template of `fellow/geometry` bfd760bc67, an RTX 5070 Ti Laptop GPU. **Against the path tracer** at
1280 × 720 (`raytracing_gi_reference` 16, 600 frames), the same arms as above, bias / error in stops:

| | as before | **per cell** |
|---|---|---|
| GI Rooms, the room lit through a doorway | +1.66 / 1.67 | **+0.69 / 0.71** |
| the lit room | +0.31 / 0.37 | **+0.11 / 0.26** |
| the corridor | −0.46 / 0.55 | −0.45 / 0.54 |
| GI Rooms (mean error) | 0.86 | **0.50** |
| GI Lab: the room; the dark room; outside (mean error) | +0.11, +0.10, +0.00 (0.10) | +0.07, +0.06, +0.00 (0.09) |
| GI Arcade: the gallery; the shutter's shade (mean error) | −0.48, −0.56 (0.31) | −0.50, −0.59 (0.32) |

As on lavapipe: the doorway room's leak a little more than halved (lavapipe: to a quarter), the lit room nearer, the
arcade's shade 0.02-0.03 stops darker.

**The GPU's time** (the renderer's pass timestamps; FellowBench at 1920 × 1080 with the showcase's GI settings, three
runs of each arm interleaved after a heat soak; the showcase's demo twice each, off-on-on-off):

| | the screen gather's pass: as before | per cell | the frame |
|---|---|---|---|
| GI Rooms | 0.478 ms | 0.512 ms | 2.30 → 2.26 ms (clocks) |
| GI Lab | 0.451 ms | 0.471 ms | 2.17 → 2.17 ms |
| GI Arcade | 0.430 ms | 0.464 ms | 2.36 → 2.38 ms |
| the showcase's demo (13 shots, the mean of the shots' means) | 0.520 ms | 0.553 ms (+0.015 to +0.045 a shot) | GPU median 8.08, 8.20 → 8.19, 8.20 ms |

**The showcase's osteria** (job m342b, `climb_look.gd --program=osteria`: CasaRosa's ground floor by day, lit through
its two arches and by its fire): from inside and from the square through the door, the frame after 300, twice each,
the pictures alike (the mean luminance within the runs' own spread, set by the fire's flicker; through the door the
mean difference 0.1 %).

## Decision

KEEP as an option, off by default (SDFGI's scenes as before). With the screen gather and the other three
(`sdfgi/bounce_probe_visibility`, `sdfgi/hit_face` 1, the Environment's `sdfgi_bounce_feedback` 1.0) for interiors with
walls thinner than two cells. The showcase turns it on (milestone 342): 0.03 ms of its 8 ms frames, its osteria as it
was, its thin-walled rooms without the leak.

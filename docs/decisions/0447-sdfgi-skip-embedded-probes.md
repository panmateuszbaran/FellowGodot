# 0447 — SDFGI's probes inside solids weigh as occluded ones

Status: **KEEP** (`rendering/fellow/sdfgi/skip_embedded_probes`, on, read at start-up; off with FellowEngine disabled:
stock's) · Branch `fellow/geometry` · Code: `servers/rendering/renderer_rd/shaders/environment/gi.glsl`
(`sdfvoxel_gi_process()`), `servers/rendering/renderer_rd/environment/gi.cpp`, `servers/rendering/fellow_settings.*` ·
Check: GI Lab's room (`gi_room`, `gi_room_dark`) and GI Arcade's four views against the path tracer on lavapipe and on
the RTX 5070 Ti laptop (milestone 300, job m300a, with the GPU time at 1080p)
(`benchmarks/tools/gi_reference_compare.py`; decision 0440 made lavapipe's SDFGI the RTX's within 0.1-0.16 stops),
320 × 180, SSAO and SSIL off; the regression suite

## Problem

After decisions 0440 and 0441 stock SDFGI's light in GI Lab's room is still a third of a stop above sixteen path-traced
bounces (its first bounce 0.62 stops above one), 0.54 stops off a pixel, where the environment's SDFGI occlusion
brings it to 0.34. Its probes sit every 8 cells (1.6 m with GI Lab's 0.2 m cells) whatever the scene; some sit inside
the room's walls, its ceiling and the ground slab. Such a probe's rays start SDFGI's probe bias (1.1 cells, more along
diagonals) out from it, which is out of a thin solid on either side: the probe sees the room and the sunlit outside at
once, and where the gather weighs it in — the floor and the ceiling along the walls, where the probe's direction is
not behind the surface — it lights the room with the outside (the ratio maps: red bands along the walls' tops and
bottoms; blue wall bottoms where probes in the ground slab saw only the slab). In GI Arcade the embedded probes (in
columns, walls, the ground) darkened what they reached instead.

## Change

`rendering/fellow/sdfgi/skip_embedded_probes` (on): the gather (`sdfvoxel_gi_process()`) reads SDFGI's distance field
at each of its eight probes; a probe inside a solid (under 0.05 cells, the integrate pass's hit) gets its weight
multiplied by 0.01, as the environment's occlusion weighs a probe that does not see the point. Where all eight are
inside, their weights keep their ratios (stock's light). Diffuse and the probes' reflections alike.

## Measurements

Bias / error in stops (`gi_reference_compare.py`, both views of the room or the arcade's four, averaged):

| GI Lab's room | against 16 bounces | first bounce against 1 |
|---|---:|---:|
| as is | +0.33 / 0.54 | +0.62 / 0.77 |
| **skip embedded probes** | **+0.27 / 0.41** | **+0.54 / 0.65** |
| rays of embedded probes from where they leave the solid (rejected) | +0.27 / 0.43 | +0.59 / 0.69 |
| both | +0.24 / 0.41 | |
| a probe's rays no further out than its nearest surface (rejected) | | +0.64 / 0.78 |
| the environment's probe bias 0.3 (not 1.1) | | +0.15 / 0.62 (the ceiling a stop dark) |
| the environment's occlusion (for comparison) | +0.09 / 0.34 | +0.45 / 0.58 |

GI Arcade against 16 bounces, as is → skipped: the colonnade along −0.04 / 0.08 → −0.02 / 0.06, the gallery −0.64 /
0.71 → −0.51 / 0.64, the shutter room −0.68 / 0.71 → −0.54 / 0.56, the tree −0.02 / 0.05 → +0.01 / 0.05; the mean
−0.34 / 0.39 → −0.26 / 0.33. Every view of both scenes as good or better, the room's too bright light down and the
arcade's too dark one up: the embedded probes' light was wrong both ways.

What is left is mostly what probes cannot see: a point's own surroundings (the room's floor under the table and in the
corners, near black in the path tracer, gets 5-25 times its light from probes 1.6 m away — SSAO's and the screen
gather's part), and the walls of a room whose probes sit beside them.

The regression suite: weather_gi and gi_cover change (with SDFGI's probes up to 50 levels, 3-5 % of their pixels by more
than 8; with the screen gather, which takes its further bounces from the probes, up to 35, under 0.3 %) — weather_gi's
walls darker where they meet the ground, gi_cover's gallery's back wall brighter, as GI Arcade's; blessed. The other 48
scenes exact.

The cost: eight more reads of a 3D texture per pixel of the GI pass, the same eight texels for every pixel between
eight probes (the occlusion reads as many).

**On the RTX** (milestone 300, job m300a, the RTX 5070 Ti laptop): GI Lab's five views at 1280 × 720 against job m296a's
path-traced reference — the room 0.57 / 0.54 → 0.41 / 0.41 stops off a pixel (bias +0.27 / +0.25 → +0.25 / +0.21), the
views outdoors 0.02-0.03 as they were; the sealed box (10 cm walls, black in the reference) a little more lit, 0.0213 →
0.0224 (its walls' probes left out, its inside takes those around it). GI Arcade's four views: 0.46 → 0.39 (bias −0.42 →
−0.33), every view better (the gallery 0.84 → 0.75, the shutter room 0.83 → 0.67). The GPU time at 1080p, three runs
each, interleaved: GI Lab 1.613 → 1.680 ms a frame (the GI pass 0.258 → 0.330 ms), GI Arcade 1.827 → 1.947 ms (0.330 →
0.416 ms): **0.07-0.09 ms of the GI pass**. Decision 0452 (milestone 302) writes each probe's weight once in SDFGI's
probe pass: 0.02-0.03 ms.

## Decision

KEEP, on: a correctness fix of the probes' interpolation, better in all six views of two scenes on lavapipe and in all
six of the RTX's room and arcade views, for 0.07-0.09 ms of the GI pass at 1080p. Rejected: tracing an embedded probe's
rays from where they leave the solid (`probe_exit_solid`, a setting while measured, removed: stock's bias already takes
most rays out of thin walls; it fixed only the ground slab's probes) and starting a probe's rays no further out than its
nearest surface (`probe_bias_free`, the same: no better — the leak is the embedded probes, not those beside a wall); a
smaller probe bias (the environment's own setting) darkens what embedded probes reach instead of leaving them out. The
environment's occlusion remains the better option for closed interiors (0.34 stops), at its cost (decision 0449: GI
Arcade a little worse with it; 0.07-0.10 ms at 1080p).

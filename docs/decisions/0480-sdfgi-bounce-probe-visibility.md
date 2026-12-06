# 0480 — SDFGI's bounce light only from the probes a surface sees (small rooms, thin walls)

Status: **KEEP as an option** (`rendering/fellow/sdfgi/bounce_probe_visibility`, off;
`bounce_probe_visibility_share` 0.5) · Branch `fellow/geometry` · Code:
`shaders/environment/sdfgi_direct_light.glsl` (`fellow_probe_seen()`, the bounce loop), `environment/gi.{h,cpp}` (the
direct-light pass's push constant), `servers/rendering/fellow_settings.{h,cpp}` · Check: FellowBench's new scene
`gi_rooms` (`benchmarks/project/scenes/gi_rooms.gd`), GI Lab and GI Arcade against the path tracer on lavapipe
(`benchmarks/tools/gi_reference_compare.py`); the regression suite

## Problem

SDFGI's probes stand 8 cells apart (1.6 m at the default 0.2 m cell) on a grid that knows nothing of walls. A room
smaller than that holds no probe, or one; its walls take their bounce light (the light SDFGI's cells carry into the
next bounce) from the eight probes around each cell, weighted by their distance and by the face's side — and with walls
thinner than a cell, those probes stand in the next room, in the open air or inside the wall itself. FellowBench's new
GI Rooms (milestone 328): two small rooms (2.5 × 2.6 × 3 m) behind 10-15 cm walls, the first lit through a window, the
second only through a doorway in the partition; a sealed closet of 5 cm boards in the sun; a corridor 1.2 m wide open at
one end. Against sixteen path-traced bounces (320 × 180, mean bias / error in stops, the screen gather as the showcase
uses it): the dark room +2.40 / 2.43, the corridor +1.60 / 1.67, the lit room +0.26 / 0.35; the closet, black in the
path tracer, 0.043 (SDFGI alone: +3.13, +3.10, +0.91; the closet 0.086).

## Change

With `sdfgi/bounce_probe_visibility`, each face of a cell (each of its six directions with light) takes a probe's light
only if it sees the probe: SDFGI's distance field marched from the empty cell in front of the face to a cell short of
the probe, a solid cell on the way hiding it; a probe inside a solid (the field under 0.05 cells at its point, decision
0447's test for the gather) is seen by no face. A face that sees less than `bounce_probe_visibility_share` of its
probes' weight takes that share of their light instead of the light of the few it sees (0: the seen probes' light,
however few; 1: always the seen share). Off, the pass is stock's.

What was tried on the way (the gather, GI Rooms' dark room and GI Lab's room, bias / error):

| | dark room | GI Lab's room |
|---|---|---|
| without | +2.40 / 2.43 | −0.10 / 0.24 |
| marched from the face's own cell (the first try) | +0.04 / 0.60 | −0.25 / 0.36 |
| from the empty cell in front | +1.60 / 1.67 | −0.25 / 0.35 |
| and the share 0.5 / 1.0 | +1.51 / +1.42 | −0.28 / −0.33 |
| **and a probe inside a solid unseen (share 0.5)** | **+1.13 / 1.31** | **−0.29 / 0.38** |

The first try's dark room was right for a wrong reason: marched from the face's own (solid) cell, its first sample fell
between the surface's solid and empty cells and hid every probe within 30 degrees of the surface. From the empty cell
in front the march is honest, and the dark room's faces saw the probes of the lit room through the doorway — at full
weight, their few the whole of their light (the share), and the probes inside the walls and the floor, whose rays start
inside a solid and see both sides (the corridor's probes stood in its wall).

## Measurements

Lavapipe, 320 × 180, against sixteen path-traced bounces (`raytracing_gi_reference` 16), bias / error in stops (the
sealed closet and box, black in the path tracer: their mean luminance):

| | the gather | **with the visibility** | SDFGI alone | with the visibility |
|---|---|---|---|---|
| GI Rooms, the lit room | +0.26 / 0.35 | **−0.06 / 0.35** | +0.91 / 1.20 | +0.67 / 1.11 |
| the dark room | +2.40 / 2.43 | **+1.13 / 1.31** | +3.13 / 3.13 | +1.90 / 1.91 |
| the corridor | +1.60 / 1.67 | **+0.47 / 0.95** | +3.10 / 3.11 | +3.09 / 3.10 |
| the closet (luminance) | 0.0429 | **0.0160** | 0.0861 | 0.0855 |
| GI Lab, the room | −0.10 / 0.24 | **−0.29 / 0.38** | +0.31 / 0.43 | +0.19 / 0.42 |
| the dark room | −0.05 / 0.19 | **−0.18 / 0.26** | +0.25 / 0.41 | +0.16 / 0.42 |
| outside | −0.00 / 0.02 | −0.00 / 0.02 | +0.01 / 0.03 | +0.01 / 0.03 |
| the sealed box (luminance) | 0.0069 | **0.0030** | 0.0226 | 0.0199 |
| GI Arcade, four views (mean) | −0.36 / 0.38 | −0.37 / 0.39 | −0.26 / 0.33 | −0.27 / 0.33 |

The small rooms much closer to the truth (GI Rooms' error 1.48 → 0.87 stops on average, the closet's light a third),
the open views and the arcade unchanged (every view within 0.02 stops). GI Lab's room 0.14-0.19 stops darker: the probes outside its walls are gone,
and with them the light that hid the gather's own deficit there (decision 0434: its first bounce dark). What is left in
the dark room is the gather's own: its pixels read the probes round them (decision 0447 skips only those inside a
solid), the lit room's through the partition among them. SDFGI alone keeps more of its leak for the same reason (its GI
pass reads the probes round each pixel): every room's bias smaller (the dark room +3.13 → +1.90, GI Lab's room +0.31 →
+0.19), the corridor and the closet, read through their walls from the probes outside, as before.

GPU time, RTX 5070 Ti laptop, job m328c (the osteria inside at 1080p, which has SDFGI; the passes' timestamps, three
runs each): SDFGI's pass 0.15-0.16 → 0.20-0.23 ms (+0.06), the frame within its run-to-run spread (9.09-9.71 against
8.77-9.70 ms).

The image regression suite with the release template (the setting off: the direct-light pass's push constant grew by a
float, its code the same): 71 of 71 as their goldens (`gi_cover` within its known one level).

## Decision

KEEP as an option, off: for interiors of small rooms and thin walls (cabins, closets, corridors, a ship's cabins) it
removes most of SDFGI's bounce leak; in larger rooms it uncovers the gather's own darkness, so it is not the default.
Next: the same visibility in the gather's own reading of the probes, which leaks across a thin wall too.

## Against stock's SDFGI occlusion (milestone 329)

Godot's own `Environment.sdfgi_use_occlusion` (off by default) weighs each probe by an occlusion its pre-pass estimates
per cell, in the direct-light pass's bounce and in the GI pass. Not measured against before. Lavapipe, the same cameras
and reference (the screen gather; bias / error in stops, the sealed spaces' luminance):

| | the gather | stock's occlusion | the visibility | both |
|---|---|---|---|---|
| GI Rooms, the lit room | +0.26 / 0.35 | −0.02 / 0.29 | −0.06 / 0.35 | −0.06 / 0.30 |
| the dark room | +2.40 / 2.43 | +1.18 / 1.33 | +1.13 / 1.31 | +1.14 / 1.30 |
| the corridor | +1.60 / 1.67 | +1.62 / 1.69 | +0.47 / 0.95 | +0.48 / 0.95 |
| the closet | 0.0429 | 0.0166 | 0.0160 | 0.0161 |
| GI Lab, the room | −0.10 / 0.24 | −0.25 / 0.35 | −0.29 / 0.38 | −0.26 / 0.36 |
| the dark room | −0.05 / 0.19 | −0.16 / 0.24 | −0.18 / 0.26 | −0.17 / 0.25 |
| the sealed box | 0.0069 | 0.0031 | 0.0030 | 0.0030 |

Stock's occlusion does most of what the visibility does in the rooms — and darkens GI Lab's room as much (the gather's
own deficit again). What only the visibility does is the corridor, whose probes stood in its wall (a probe inside a
solid unseen). Both together are the visibility alone within 0.05 stops. The visibility stays an option; for interiors
of thin walls either, and the visibility where probes may stand in the walls.

## What is left (milestone 329)

The gather's first bounce alone (`env.sdfgi_bounce_feedback` 0) against the path tracer's (`raytracing_gi_reference`
1), GI Rooms' views, mean luminance:

| | the gather's first bounce | the path tracer's | all bounces: the gather · with the visibility · the path tracer |
|---|---|---|---|
| the dark room | 0.0006 | 0.0006 (+0.13 stops) | 0.0124 · 0.0043 · 0.0015 |
| the corridor | 0.0206 | 0.0128 (+0.69 stops) | 0.0345 · 0.0228 · 0.0201 |
| the lit room | 0.0205 | 0.0209 (−0.03 stops) | 0.0274 · 0.0250 · 0.0260 |

The dark room's first bounce is right: the gather's rays do not leak through the partition. What is left there is in
the further bounces, which come through SDFGI's probes — with the visibility, the one or two probes the room holds or
sees through its doorway stand for the whole room (the probe by the doorway sees the lit room): 3.8 times the path
tracer's further light, where it was 12.3 times without the visibility. That is the probes' spacing, which this decision cannot change. The
corridor's first bounce is 0.69 stops bright on its own: its light reaches the gather's rays down a 1.2 m corridor of
10 cm walls (six cells wide) — the next thing to look at there.

# 0441 — SDFGI's probes' light at the scale of Godot's sky light (π, not 4)

Status: **KEEP** (`rendering/fellow/sdfgi/exact_probe_light`, on, read at start-up) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/environment/sdfgi_integrate.glsl` (its store), `environment/gi.cpp`,
`servers/rendering/fellow_settings.*` · Tool: `benchmarks/project/bench/scene_base.gd` (`--sun_sky_only=1`: the sun
draws the physical sky and lights nothing) · Check: GI Lab and GI Arcade against the path tracer on lavapipe (which
decision 0440 made the RTX's within 0.1-0.16 stops), the sky alone with and without SDFGI, the regression suite; GI
Lab on the RTX afterwards (job m297a).

## Problem

Decision 0440 left stock SDFGI's first bounce in GI Lab's room about twice the path tracer's on every driver (+0.97
stops against one bounce; +0.72-0.78 against sixteen with its bounce feedback), where FellowEngine's screen gather is
within 0.1.

## What was found

**A constant.** SDFGI's probes project their rays' light onto spherical harmonics with 4 / ray count
(`sdfgi_integrate.glsl`, MODE_PROCESS) where the Monte Carlo projection is 4π / ray count: the stored coefficients are
the light's coefficients over π. The fog's ambient reads them right (the first coefficient times √π / 2: the mean
radiance). The store, which turns them into the octahedral irradiance every reader samples (the screen pass, the bounce
feedback, transparent objects, hair) and into the radiance of rough reflections, multiplies by 4 where π turns them
back (irradiance over π with the cosine lobe's 1, 2/3, 1/4; radiance with 1): **every probe 4/π = 1.27 times (0.35
stops) too bright.**

**The sky alone** (GI Lab's outdoor views, `--sun_sky_only=1`: no direct light, no light in SDFGI's cells, only the
sky through the probes' rays), SDFGI's light on the open ground against Godot's own sky ambient (SDFGI off; the median
over the nearest fifth of the picture, in stops): stock +0.29 (outside) / +0.42 (overview); with π −0.06 / +0.07.

**The rest of the room's excess is leaks**, not scale: maps of SDFGI against the path tracer put it along the room's
edges and beside the window — probes embedded in the sunlit roof slab and front wall (the probes are 1.6 m apart, and
whole rows of them fall inside the 30 cm slab and wall; their rays start inside and read the sunlit cells: 0.5-0.7
where the room's free probes read 0.03-0.28) and probes in the window seeing outdoors, interpolated into the room. Leaving the embedded probes out of the
screen's interpolation (an experiment: the distance field read at each of the 8 probes) took off another 0.07-0.10;
the environment's own SDFGI occlusion (`sdfgi_use_occlusion`, off by default in Godot) 0.17-0.25.

## Change

`rendering/fellow/sdfgi/exact_probe_light` (on; read at start-up; off with FellowEngine): the store multiplies by π.
One constant; the frame changes wherever SDFGI's probes light it.

## Measurements

GI Lab's room and its dark side on lavapipe (320 × 180, 240 frames; `sdfgi/precise` on), bias / error in stops:

| | stock (4) | π | π, the environment's occlusion on |
|---|---:|---:|---:|
| SDFGI's first bounce against one bounce | +0.97 / +0.87 (error 0.98) | +0.65 / +0.59 (0.77) | +0.51 / +0.39 (0.58) |
| SDFGI against sixteen bounces | +0.78 / +0.70 (0.80) | +0.34 / +0.32 (0.54) | +0.11 / +0.07 (0.34) |
| the screen gather's first bounce against one | +0.10 / +0.15 (0.26) | +0.09 / +0.13 (0.25) | |
| the screen gather (no screen trace) against sixteen | +0.07 / +0.12 (0.21) | −0.10 / −0.02 (0.23) | |

The gather's first bounce reads no probe (unchanged); its further bounces come through the probes' light fed back into
SDFGI's cells, now a little darker.

GI Arcade against its sixteen bounces (the gallery / the shutters; lavapipe, `sdfgi/precise` on):

| | stock (4) | π |
|---|---:|---:|
| the screen gather, curtains voxelized | −0.51 / −0.71 | −0.60 / −0.79 |
| the screen gather under covers (decision 0437) | −0.04 / −0.21 | −0.13 / −0.29 |
| SDFGI alone, curtains voxelized | −0.29 / −0.29 | −0.64 / −0.68 |
| SDFGI alone under covers | +0.20 / +0.15 | −0.16 / −0.24 |
| along the colonnade, the tree (every arm) | within 0.04 | within 0.04 |

Here the excess had hidden an error the other way: the gallery is dark because of its voxelized curtains (decision
0437), and stock's 27 % had made SDFGI alone look half as far off. Under covers SDFGI alone stays as close as before
(0.16-0.24 off, the other side).

The regression suite on lavapipe (the editor build and the release template): 48 of 52 scenes exact; the four SDFGI
pictures a little darker (`base/weather_gi` and `base/gi_cover` up to 15-17 levels in 38-58 % of their pixels, the
screen gather's two under 1 %), looked at and blessed; FellowEngine off exact.

**On the RTX** (milestone 297, job m297a: 1280 × 720, 600 frames, against job m296a's references): SDFGI's first bounce
in the room +0.65 / +0.57 against one bounce (stock +0.97 / +0.85), SDFGI against sixteen +0.27 / +0.25 (stock +0.72 /
+0.63); outdoors (the outside and overview views) 0.00 to +0.02 (stock +0.02 to +0.05) — lavapipe's numbers within 0.07.

## Decision

KEEP, on: SDFGI's probes at the scale of the rest of Godot's light (its sky ambient, its fog's ambient from the same
coefficients), half of stock SDFGI's excess in a room gone. Kept out: the embedded probes' exclusion (8 more fetches
per pixel in four shaders for 0.07-0.10, where the environment's occlusion already does more); making the
environment's occlusion the default (an Environment property, the user's). Next: the leaks that remain — the probes in
the window and the wall, which the occlusion only halves.

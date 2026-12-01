# 0440 — SDFGI the same on every driver: its distance field in 16 bits, unlit cells' anisotropy 0

Status: **KEEP** (`rendering/fellow/sdfgi/precise`, on, read at start-up; the diagnostics `debug/sdfgi_dump_frame`,
`debug/sdfgi_dump_frames`, `debug/sdfgi_load_frame`) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/environment/gi.{h,cpp}`, `shaders/environment/sdfgi_preprocess.glsl`,
`shaders/environment/sdfgi_direct_light.glsl`, `forward_clustered/render_forward_clustered.cpp`,
`servers/rendering/fellow_settings.*` · Tool: `benchmarks/tools/sdfgi_dump_compare.py` (new) · Check: GI Lab with
SDFGI dumped at its 200th probe update on lavapipe (Mesa 25.2.8) and on the RTX 5070 Ti laptop (job m296b, 320 × 180,
about 12 s of GPU time), one update of each from lavapipe's state, a CPU replica of SDFGI's shadow march; GI Lab and
GI Arcade against the path tracer (decision 0308's method) on lavapipe and on the RTX (jobs m296a and m296c, 1280 × 720)

## Problem

Decision 0438 left SDFGI about 1.4 stops apart between lavapipe and the RTX in rooms (GI Lab's room: −0.74 on lavapipe,
+0.73 on the RTX against sixteen path-traced bounces; GI Arcade's gallery a stop darker on lavapipe), and put it in
SDFGI's further bounces because FellowEngine's screen gather's first bounce agreed. The RTX's captures of milestone 296
(job m296a, the current build) moved it: **SDFGI's own first bounce** (its bounce feedback 0) against the one-bounce
reference is −0.04 on lavapipe and +0.97 on the RTX. The split is in SDFGI's cells or probes before any feedback.

## The tool

`rendering/fellow/debug/sdfgi_dump_frame` = n writes SDFGI's state after its n-th probe update to
`user://fellow_sdfgi_<n>.bin` (`debug/sdfgi_dump_frames` for as many updates in a row): per cascade its distance
field, the cells' light (E5B9G9R9) and anisotropy, the solid cells (position, albedo, facing, static light), the
probes' history and averages, the dynamic lights as the update saw them, the baked exposure normalization; the probes'
octahedral irradiance and occlusion. `debug/sdfgi_load_frame` = n replaces the state after the n-th update by
`user://fellow_sdfgi_load.bin`, so that the next update of two drivers starts from the same data (on lavapipe a dump
loaded at its own update gives the next one bit for bit). `benchmarks/tools/sdfgi_dump_compare.py` compares two dumps
per cascade (`--base` for one update from the same data, `--box` for a region). About 220 MB a dump; a stall.

## What it found

GI Lab's room view, SDFGI's bounce feedback 0, update 200 (lavapipe against the RTX):

* **The same inputs**: the solid cells and their albedo and facing identical, the distance field 99.0-99.4 % of its
  cells equal in the finest three cascades, the sun's light in the cells' list identical (energy 2.5, the same
  direction), the exposure normalization 1 on both.
* **The cells' light**: where both light a cell, bit for bit the same; but the RTX lights 3146 cells of the finest
  cascade (and 928 of the next) that lavapipe leaves black — walls facing the sun (+x and +z faces: lavapipe lights
  193 and 220 of 3009 and 3773, the RTX 1568 and 1739) and part of the sun's patch through the room's window. The
  probes then read the RTX's cells brighter: their averages +0.68, +0.56, +0.27 and +0.07 stops from the finest
  cascade to the coarsest.
* **Unlit cells' anisotropy**: their light's shares per face are 0 / 0; lavapipe stores the NaN in its UNORM texture
  as 1, the RTX as 0 (every unlit cell, both ways; lit cells bit for bit equal).
* **One update from lavapipe's state** on the RTX lit 749 more cells of the finest cascade in that one update (a
  quarter of the cells are lit per update) — the RTX's direct-light pass disagrees with lavapipe's on the same data.
* **Without the shadow march** (an experiment: `hit = false`) lavapipe lights every one of those cells: its march
  reports them shadowed.
* **A CPU replica** of `sdfgi_direct_light.glsl`'s directional march over the dumped distance field, with exact
  trilinear filtering: none of 60 sampled RTX-only cells shadowed, 59 of 60 cells both leave unlit shadowed, none of the
  cells both light — the RTX's answer. With the filtered value rounded to 8 bits: 59 of the 60 RTX-only cells
  shadowed — lavapipe's answer. With the filter's weights rounded to 8 bits (and the result kept wide): the RTX's.

**The cause**: SDFGI's distance field is an 8-bit texture read with linear filtering, and its marches stop within a
thousandth of a cell of a surface (the direct light's shadow rays: `distance < 0.001`). A sun ray starts half a cell
off its own cell toward the light; beside a wall facing the sun its first sample lies a fraction of a cell into the free
space, where the filtered distance is 0.1-0.5 of a cell. Vulkan lets a driver filter an 8-bit texture at 8 bits —
llvmpipe's 8-bit path does — and the sample rounds to 0: "hit", the wall in its own shadow. An RTX filters in more bits
and the wall is lit. Floors (whose first sample lies further out) are lit on both. Stock SDFGI depends on a filtering
precision Vulkan does not promise.

## Change

`rendering/fellow/sdfgi/precise` (on; read at start-up; off with FellowEngine): SDFGI's distance field is `R16_UNORM`
where the device can store and linearly filter it (else 8 bits as before), its store pass's image declared `r16`; and
an unlit cell's anisotropy is 0 (what the RTX stored), not 0 / 0. Every reader of the field reads `.r` as before: the
same distances, in 16 bits (the diagonal distances no longer rounded to whole 8-bit steps). 2 MB more per cascade.

## Measurements

The dumps with the change on lavapipe against the RTX's without it: the cells' light the same (+0.000, every cell of
the finest three cascades; −0.012 in the coarsest), the anisotropy the same, the probes' averages +0.004 to +0.008
stops, their octahedral irradiance +0.002 to +0.007 (before: +0.56 to +0.68, +0.61 to +0.74).

GI Lab's room against the path tracer (bias in stops; lavapipe at 320 × 180, 240 frames; the RTX at 1280 × 720, 600):

| | lavapipe before | lavapipe with `sdfgi/precise` | the RTX |
|---|---:|---:|---:|
| SDFGI's first bounce (feedback 0) against one bounce: the room / its dark side | −0.04 / −0.05 | +0.97 / +0.87 | +0.97 / +0.85 |
| SDFGI against sixteen bounces | −0.72 / −0.60 | +0.78 / +0.70 | +0.72 / +0.63 |
| the screen gather's first bounce against one bounce | −0.22 / −0.15 | +0.10 / +0.15 | +0.04 / +0.05 |
| the screen gather (no screen trace) against sixteen | −0.88 / −0.71 | +0.07 / +0.12 | −0.01 / +0.02 |

The platforms' split, 1.4-1.5 stops, is gone: within 0.1. Lavapipe's SDFGI first bounce had matched the reference by
accident (its sunlit walls dark); on every driver stock SDFGI's first bounce in GI Lab's room is about twice the
path tracer's, and FellowEngine's screen gather (decision 0308) is within 0.1 of it.

GI Arcade against its path tracer (bias / error; lavapipe at 320 × 180 with the change against milestone 294's
lavapipe without it and the RTX's job m296a without it):

| | lavapipe before | lavapipe with `sdfgi/precise` | the RTX |
|---|---:|---:|---:|
| the gather, curtains voxelized: the gallery / the shutters | −1.57 / −1.80 | −0.51 / −0.71 | −0.67 / −0.76 |
| the gather, curtains left out of SDFGI | +0.15 / +0.28 | +0.81 / +0.94 | +0.76 / +0.90 |
| the gather under covers (decision 0437) | −0.58 / −0.77 | −0.04 / −0.21 | −0.15 / −0.25 |
| SDFGI alone, curtains voxelized | −1.91 / −1.72 | −0.29 / −0.29 | −0.45 / −0.43 |
| SDFGI alone under covers | −0.82 / −0.75 | +0.20 / +0.15 | +0.16 / +0.09 |
| all four cameras, the gather: voxelized / left out / covers (error) | 0.89 / 0.27 / 0.38 | 0.34 / 0.49 / 0.15 | 0.40 / 0.48 / 0.16 |

Within 0.16 of the RTX where lavapipe was up to 1.3 stops off; on both the covers are now the best of the three arms
(decision 0437's verdict on lavapipe, "between the alternatives", was lavapipe's dark walls).

On the RTX the setting barely changes the frame (job m296c against m296a, 1280 × 720, 600 frames; about a minute of
GPU time): GI Lab's room and GI Arcade's gallery and shutters +0.005 to +0.024 stops, 0.03 off a 4 × 4 block on
average — SDFGI +0.73 / +0.66 against sixteen bounces (was +0.72 / +0.63), its first bounce +0.97 / +0.86 (+0.97 /
+0.85), the gather −0.01 / +0.02, GI Arcade's gather −0.65 / −0.75 and under covers −0.14 / −0.23 (−0.67 / −0.76,
−0.15 / −0.25). The RTX's dump with the setting against lavapipe's: the distance fields equal, the cells' light equal
(+0.006 in the coarsest cascade), the probes' averages and irradiance −0.003 to −0.008 stops.

The regression suite on lavapipe (the editor build and the release template): 48 of 52 scenes exact; the four SDFGI
pictures changed (`base/weather_gi`, `base/gi_cover`, `sdfgi_gather/weather_gi`, `sdfgi_gather/gi_cover`: in
`gi_cover` 44 % of the pixels by more than 8 levels — the gallery's sunlit walls now in SDFGI's cells, its shade lit
from them as on the RTX; in `weather_gi` 0.7-11 %), looked at and blessed; FellowEngine off (`stock`) exact.

## Decision

KEEP, on: SDFGI no longer depends on a filtering precision or a NaN conversion Vulkan leaves to the driver, and
lavapipe's GI numbers hold for interiors too — decision 0438's rule (interiors' absolute numbers from the RTX) is
withdrawn. Rejected: a march that tests a hit within half an 8-bit step (it would shadow differently on every driver
from stock), and filtering the field by hand with eight fetches per sample (eight times the reads of every march).
Next: stock SDFGI's first bounce twice the path tracer's in a room (now measurable in the cloud) — its probes' light
read where the screen gather's rays see something else.

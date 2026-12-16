# 0603 — Compatibility's reflection probes filtered and read as Forward+'s

Status: **KEEP** (`shading/compatibility_linear_probes`, off, start-up: its probes' levels now made and read as
Forward+'s) · Branch `fellow/geometry` · Code: `drivers/gles3/storage/light_storage.cpp`,
`drivers/gles3/effects/cubemap_filter.{h,cpp}`, `drivers/gles3/shaders/scene.glsl` · Check: the regression suite's
groups with the option.

## Problem

Decision 0602 found that Compatibility's sky radiance levels were filtered for another roughness than the one the scene
reads them at. Its reflection probes have a mismatch of their own:

| | levels (a 256 probe) | level *i* filtered for roughness | a roughness *r* read at |
|---|---|---|---|
| Forward+ | 8 (256 to 2) | (*i* / 7)² | √*r* × 7 |
| Compatibility, stock | 7 (256 to 4) | (*i* / 6)² | *r* × 7 (`MAX_ROUGHNESS_LOD`) |

Read at the roughness instead of its square root, a probe's reflection came from a level filtered for a far smoother
surface: roughness 0.25 reads level 1.75, filtered for about 0.085. Above roughness 0.86 the read passed the last
level. Stock's `REFLECTION_PROBE_MAX_LOD` (8) is defined and never used.

## Change

With `shading/compatibility_linear_probes`, a probe's levels are made and read as Forward+'s:
* Forward+'s number of levels: the `roughness_layers` setting (8), at most the size's levels; one more than stock's, so
  `MAX_ROUGHNESS_LOD` is the last level. Level *i* is filtered for roughness (*i* / 7)², as stock's formula gives with
  that count.
* Forward+'s samples, as decision 0602 takes them for the sky. Forward+ draws a probe's levels at halving sizes, as a
  cubemap's are, so each sample's level is measured in texels of the level drawn.
* The scene reads a probe at √*r* × `MAX_ROUGHNESS_LOD`.

## Measurements

Every base scene on Compatibility (llvmpipe, every Compatibility option) against Forward+'s goldens, levels mean
(pixels more than 16 levels off; the largest difference):

| scene | before | with this change |
|---|---:|---:|
| `probe_room` | 0.407 (490; 112) | **0.339** (58; 85) |
| `lights` | 0.101 (195; 241) | 0.145 (166; **104**) |

* Only these two of the 61 base scenes have a reflection probe; the other 59 are unchanged. Compatibility's mean outside
  GI stays at 0.409 levels.
* `probe_room`'s glossy floor reflects the room as on Forward+: its pixels more than 16 levels off fall from 490 to 58.
* In `lights` the chrome sphere (roughness 0.1) comes closer: its worst pixel goes from 241 levels off to 104. Its floor
  (roughness 1) goes from 0.2 levels too dark to 0.3 too bright on average. It reads the probe's last level, 2 × 2
  texels on both renderers, where the octahedral map and the cube's faces differ, so the mean rises from 0.10 to 0.15.

The suite's groups with the option: 13 of their 119 pictures changed, all `probe_room` and `lights`. `probe_room` came
closer to Forward+'s golden in each of its three groups. `lights` changed by at most a level in the four groups without
the light grid; in the six with it, its worst pixel went from 241 levels off to 100-104 and its mean rose by 0.04-0.06.
The 13 are the new goldens.

**Cost.** Not measured: there is no GPU here. One more level of 2 × 2 texels a probe. The filter reads about as
decision 0602's does for a 256 sky, when a probe is drawn.

The suite: 318 of 319 scenes identical to their goldens (13 pictures of the Compatibility groups re-blessed) and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation, in its release picture of `sdfgi_gather` too);
every other release picture identical to the editor build's; no errors; 115 minutes.

## Decision

KEEP, as part of the option that makes Compatibility's probes as the other renderers make them.

# 0603 — Compatibility's reflection probes filtered and read as Forward+'s

Status: **KEEP** (`shading/compatibility_linear_probes`, off, start-up: its probes' levels now made and read as Forward+'s)
· Branch `fellow/geometry` · Code: `drivers/gles3/storage/light_storage.cpp`, `drivers/gles3/effects/cubemap_filter.{h,cpp}`,
`drivers/gles3/shaders/scene.glsl` · Check: the regression suite's groups with the option.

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

GAP_LINE

GROUPS_LINE

**Cost.** Not measured: there is no GPU here. One more level of 2 × 2 texels a probe. The filter reads about as
decision 0602's does for a 256 sky, when a probe is drawn.

SUITE_LINE

## Decision

KEEP, as part of the option that makes Compatibility's probes as the other renderers make them.

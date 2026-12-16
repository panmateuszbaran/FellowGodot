# 0602 — Compatibility's sky radiance filtered as Forward+'s

Status: **KEEP** (`shading/compatibility_sky_radiance`, off, start-up: its levels now filtered as Forward+'s) · Branch
`fellow/geometry` · Code: `drivers/gles3/effects/cubemap_filter.{h,cpp}`, `drivers/gles3/shaders/effects/cubemap_filter.glsl`,
`drivers/gles3/rasterizer_scene_gles3.cpp` · Check: the regression suite's groups with the option.

## Problem

`glossy_horizon` is a black, roughness-0.25 floor reaching to the horizon under a procedural sky. On Compatibility with
every option it was 1.20 levels from Forward+ (max 11): up to 9 levels brighter just below the horizon, within a level
further down. The same floor as a mirror (roughness 0, the sky's radiance as drawn, no filtering) was 0.27 levels from
Forward+, so the difference was in how the radiance's blurred levels were made.

Both renderers read a surface's reflection of the sky from a chain of levels, each blurred by a GGX lobe for one
roughness, at a level proportional to the square root of the surface's roughness:

| | levels read | level *i* filtered for roughness | a roughness *r* read at |
|---|---|---|---|
| Forward+ (and Mobile) | 8 layers | (*i* / 7)² | √*r* × 7 |
| Compatibility, stock | 7 (a 256 cubemap's 256 to 4) | (*i* / 6)² | √*r* × 5 (`RADIANCE_MAX_LOD`) |

Stock's filter divides by the chain's length less one, which is 5 only for a 128 cubemap. At the default size of 256,
a surface reads a level filtered for 0.69 times its roughness, a sharper reflection. The sky's ambient light (read at
level 5) was filtered for roughness 0.69 instead of 1.

The samples differ too:

| | Forward+ (`octmap_roughness.glsl`) | Compatibility, stock |
|---|---|---|
| samples a texel | 64 (128 at roughness 1) | 8, 16, 32, then 128 (levels 1 to 4 and up) |
| each sample's source level | the texel of a full-size layer, read in a half-size source | the texel of the level drawn, plus 1 to 4 levels |
| the samples' frame | about the vertical | about the cube's z axis |

Three experiments on `glossy_horizon` (debug builds, not kept):

| change | levels from Forward+ (max) |
|---|---:|
| none | 1.20 (11) |
| level *i* filtered for (*i* / 5)² | 0.38 (4) |
| 8 levels, (*i* / 7)², read at √*r* × 7 | 0.50 (4) |
| (*i* / 5)² and Forward+'s samples | **0.18 (1)** |

The 8-level experiment was further away than the first: a cubemap's levels halve in size, and Forward+'s layers do not.

## Change

With `shading/compatibility_sky_radiance`, the sky's radiance levels are filtered as Forward+ filters its layers:
* Level *i* holds roughness (*i* / 5)², the roughness the scene reads it at. Level 6 of a 256 cubemap (4 × 4 texels),
  never read, holds roughness 1 too.
* Its samples are Forward+'s:
  * the `ggx_samples` setting (at most 64) times 4 times the roughness, in whole 64s and at least 64;
  * each read from the source's level Forward+ would read. Its texel covers the sample's solid angle as one of Forward+'s
    256² layer texels does, read in its 128² source; on a cubemap with 256² faces that is ½ log₂ 24 ≈ 2.29 levels
    higher;
  * in Forward+'s frame, about the vertical.

Reflection probes keep stock's filter: they are read at √*r* × 8 (`REFLECTION_PROBE_MAX_LOD`), another mismatch, for a
milestone of their own.

## Measurements

GAP_LINE

**Cost.** Not measured: there is no GPU here. The filter runs when the sky changes (once for a still sky, spread over
frames for one that moves). For a 256 sky it reads its source about 8.4 million times, five times stock's 1.6 million:
64 samples a texel on the large levels, where stock took 8 to 32. Forward+ reads about 33.5 million for the same sky.

SUITE_LINE

## Decision

KEEP, as part of the option that makes Compatibility's sky radiance as the other renderers make it.

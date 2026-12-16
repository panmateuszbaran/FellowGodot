# 0602 — Compatibility's sky radiance filtered as Forward+'s

Status: **KEEP** (`shading/compatibility_sky_radiance`, off, start-up: its levels now filtered as Forward+'s) · Branch
`fellow/geometry` · Code: `drivers/gles3/effects/cubemap_filter.{h,cpp}`,
`drivers/gles3/shaders/effects/cubemap_filter.glsl`, `drivers/gles3/rasterizer_scene_gles3.cpp` · Check: the regression
suite's groups with the option.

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
| each sample's source level | a full-size layer's texel, in a half-size source | the drawn level's texel, plus 1 to 4 |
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
  * each read from the source's level Forward+ would read: the level whose texel covers the sample's solid angle as a
    texel of Forward+'s 256² layer does, read in its 128² source. On a cubemap with 256² faces that is ½ log₂ 24 ≈ 2.29
    levels higher;
  * in Forward+'s frame, about the vertical.

Reflection probes keep stock's filter. They have a mismatch of their own, for a milestone of their own: Compatibility
reads them at *r* × 7 (`MAX_ROUGHNESS_LOD`, linear in the roughness), Forward+ at √*r* × 7.

## Measurements

Every base scene on Compatibility (llvmpipe, every Compatibility option) against Forward+'s goldens, levels mean
(pixels more than 16 levels off):

| scene | before | with this change |
|---|---:|---:|
| `glossy_horizon` | 1.198 (0) | **0.182** (0) |
| `weathering` | 0.736 (0) | **0.098** (0) |
| `interiors` | 0.429 (0) | **0.060** (0) |
| `snow_patches` | 0.565 (0) | **0.193** (0) |
| `face` | 0.453 (0) | **0.151** (0) |
| `water` | 0.410 (0) | **0.171** (0) |
| `materials` | 1.175 (668) | **0.855** (627) |
| `geometry` | 0.741 (840) | **0.480** (1) |
| `sky_panorama` | 0.767 (2023) | **0.551** (357) |
| `ripples` | 0.188 (0) | 0.241 (0) |
| `snow` | 0.290 (159) | 0.364 (160) |

* Of the 57 scenes outside GI, 36 come closer, 19 are unchanged (no sky in their light) and two go further.
* Compatibility's mean outside GI falls from 0.534 levels to **0.409**. 51 of the 61 scenes are within a level of
  Forward+ (47 before), 43 within half a level (37).
* `ripples` and `snow` go further by under a tenth of a level. Below the horizon they were too warm (red 0.2 levels too
  bright on average, blue 0.4 too dark) and are now neutral, but 0.3 to 0.5 levels too bright: the sky's light on rough
  surfaces now comes from a level filtered for their roughness, slightly brighter than Forward+'s.

The suite's Compatibility groups: 70 of their 183 pictures changed, all in the 24 groups with the option. Against
Forward+'s golden of the same scene, 56 came closer and 14 went further, these in groups with only some of the options
(with every option, `crowd`, `probe_room` and `refraction` come closer). The 70 are the new goldens.

**Cost.** Not measured: there is no GPU here. The filter runs when the sky changes (once for a still sky, spread over
frames for one that moves). For a 256 sky it reads its source about 8.4 million times, five times stock's 1.6 million:
64 samples a texel on the large levels, where stock took 8 to 32. Forward+ reads about 33.5 million for the same sky.

The suite: all 319 scenes identical to their goldens (70 pictures of the Compatibility groups re-blessed); the release
template's pictures identical to the editor build's but `gi_cover`'s, 1 level off in 2.1 % of its pixels (SDFGI's known
variation); no errors; 111 minutes.

## Decision

KEEP, as part of the option that makes Compatibility's sky radiance as the other renderers make it.

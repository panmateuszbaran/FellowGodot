# 0601 — Compatibility's area light textures blurred with the compute version's exact arithmetic

Status: **KEEP** (`lights/compatibility_area_textures`, off, start-up: a fix of its blur) · Branch `fellow/geometry` ·
Code: `drivers/gles3/shaders/effects/fellow_projectors.glsl` (`mode_blur`).

Check: the regression suite's Compatibility groups with `screen_light`.

## Problem

`screen_light` was Compatibility's largest gap from Forward+ outside GI and the compute-only features: 2.02 levels.
The room is lit by an AreaLight3D showing a SubViewport's picture. It was less blue on Compatibility, the blue band in
the middle of the picture weaker on the walls and the floor.

Decision 0557 blurs an area texture's mip levels as the other renderers do: each level from the one above through a
7 × 7 gaussian at its pixel centres, with the compute blur's weights. Four experiments, each reading one level on both
renderers (a still picture, debug builds, not kept), found where the renderers part:

| level read | levels from Forward+ |
|---|---:|
| as the scene reads it | 2.28 |
| 0 (the texture as copied) | 0.47 |
| 2 | 0.10 |
| the smallest (7; the picture is 160 × 90) | 2.29 |

The smallest levels differ. Decision 0557's blur clamps a tap to the level, but the compute version does it differently.
It loads texels in pairs, so a tap past an edge lands on one of the last two texels, keeping its parity. At a level two
texels high (level 5, 5 × 2), every tap alternates between the two rows. The compute version also sums each row first,
then the rows.

## Change

Compatibility's area texture blur now uses the compute version's arithmetic exactly, as the Mobile renderer's raster
pass does (decision 0595):
* each tap's position with the compute version's edge clamp, which keeps its parity;
* the weights summed row by row, in its order: the centre, +1 to +3, then −1 to −3.

The levels are the same size and are read the same way. Projectors and light functions do not use this pass.

A second change was tried and not kept. It darkened a tap at a place's edge as the other renderers' atlas does, with
transparent black around each texture. It moved no measurement by a thousandth of a level.

## Measurements

Every base scene on Compatibility (llvmpipe, every Compatibility option) against Forward+'s goldens, levels mean
(pixels more than 16 levels off):

| scene | before | with this change |
|---|---:|---:|
| `screen_light` | 2.022 (33) | **0.043** (33) |

`screen_light` is the only base scene with an area light, and the pass runs only for area textures, so the other 60
are as before: Compatibility's mean outside the GI scenes falls from 0.569 levels to 0.534. 47 of the 61 scenes are now
within a level of Forward+.

The Compatibility groups (183 pictures) differ from their goldens only in `screen_light`, in the three groups that show
it (`compatibility_area_textures`, `compatibility_area_textures_units`, `compatibility_linear_materials`). Its new
pictures are bluer, as on Forward+; they are the new goldens.

No cost: the same 49 taps a texel, when a texture's levels are made.

The suite: 318 of 319 scenes identical to their goldens (the three `screen_light` pictures of the Compatibility groups
re-blessed) and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation, in its release picture of
`sdfgi_gather` too); every other release picture identical to the editor build's; no errors; 113 minutes.

## Decision

KEEP: a fix of decision 0557's blur, under its option. With it, an area light's texture lights a room on Compatibility
as it does on Forward+.

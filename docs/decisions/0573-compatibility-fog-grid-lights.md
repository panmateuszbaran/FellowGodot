# 0573 — the volumetric fog on Compatibility lit by the light grid's lights

Status: **KEEP** (part of `post/volumetric_fog/compatibility` with `lights/compatibility_light_grid`) · Branch
`fellow/geometry` · Code:
* `drivers/gles3/shaders/effects/fellow_volumetric_fog.glsl`: the density pass reads the grid (`USE_GRID`);
* `drivers/gles3/effects/fellow_volumetric_fog.{h,cpp}`: the grid's textures and parameters bound for it;
* `drivers/gles3/rasterizer_scene_gles3.cpp`: the blocks' lights that are in the grid marked.

Check: the regression suite's `compatibility_grid` group (`many_lights_fog`).

## Problem

Decision 0570 lit Compatibility's volumetric fog with the omni and spot lights of the scene's light blocks: 32 of each
kind. Decision 0571's light grid draws every light in view on surfaces, up to 1,024, but the fog still read only the
blocks' 32 nearest. Forward+'s fog reads its clusters, every light. In a street of a hundred lamps under fog the lamps
lit the road and the façades, but only the nearest 32 lit the fog.

## Change

With the grid on, the fog's density pass reads it as the scene shader does. A froxel's sample has a place on the screen
(its x and y in the volume, 0 at the top as the grid) and a depth: they give its tile and its depth bin. The lights of
the tile's mask within the bin's range are evaluated with decision 0570's terms (range, cone, projector, phase, fog
energy); the grid's light texture holds each light's fog energy in its padding, as the blocks do.

The blocks' lights that are in the grid are marked in their padding (`pad[2]` −1) and left out of the density pass's
loops over the blocks, which keep the lights not in the grid (baked static, or lighting some layers only). Shadowed
lights keep their passes over the atlas (decision 0570).

## Measurements

The suite's new `many_lights_fog`: `many_lights`' street (160 lights) under volumetric fog (density 0.03, 64 m).
Compatibility with every option against Forward+'s golden, lavapipe:

| | mean levels | pixels over 16 |
|---|---:|---:|
| without the grid (`compatibility_all`) | 66.056 | 143 949 |
| the grid, the fog from the blocks (milestone 415's build) | 0.593 | 756 |
| **the grid, the fog from the grid** | **0.437** | **0** |

The difference is the far lamps' glow in the fog down the street, where the blocks' nearest 32 lights stop. The other
Compatibility pictures of the suite are unchanged: their scenes have fewer lights than the blocks hold, or no fog with
the grid.

No GPU here. The density pass's cost now follows a froxel's lights in the grid rather than the blocks' 64; it reads
two textures more.

The suite: 201 scenes (3 new: `many_lights_fog` in `base`, `compatibility_all` and `compatibility_grid`), 200 identical
to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); the release template's
pictures identical to the editor build's; no errors; 82 minutes.

## Decision

KEEP, as part of the fog option with the grid on.

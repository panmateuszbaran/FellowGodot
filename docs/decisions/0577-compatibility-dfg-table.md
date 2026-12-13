# 0577 — Compatibility's environment BRDF table: Forward+'s integral, crowded towards grazing angles

Status: **KEEP** (a correction inside `shading/compatibility_multiscatter`, off, start-up) · Branch `fellow/geometry` ·
Code: `drivers/gles3/shaders/scene.glsl` (`FELLOW_DFG`, `fellow_dfg()`) · Check: the regression suite's groups with the
option, `glossy_horizon` (new)

## Problem

After milestone 418 the suite's `water` scene was still 6.8 levels from Forward+ on Compatibility with every option,
nearly all of it in the distance: from about 15 m to the horizon Compatibility's water was 13-28 levels brighter. Its debug views (roughness, Fresnel, the screen-space reflections' weight, the refracted light) were the same
on both renderers, within 0.07 levels. Two things differ after them:
* without the water's screen-space reflections, Godot's image-based specular light was 3.8 levels off;
* with them, what they read from the screen (below, Next).

A black floor of roughness 0.3 under the same sky showed the first alone: Compatibility 5.2 levels from Forward+,
the floor 25-30 levels brighter towards the horizon, the same within 1 level near the camera; at roughness 0.05 within
0.7 levels; a white metal floor within 1.6 levels. A rough dielectric seen at a grazing angle is where the environment
BRDF's `x` (the part f90 scales, nearly all of a dielectric's reflection there) changes fastest.

Decision 0564 gave Compatibility a 16 × 16 table of "the same integral as the other renderers' DFG table", computed
with height-correlated Smith visibility. Forward+'s table (`integrate_dfg.glsl`, 128 × 128 half floats made at start-up)
integrates the separable Smith-Schlick term with `k = roughness² / 2`, 1 024 samples a texel. The two differ most at
grazing angles on rough surfaces: at roughness 0.3 and NdotV 0.01, `0.98 x + 0.02 y` is 0.42 in Compatibility's table and
0.31 in Forward+'s; stock Compatibility's Lazarov fit, which the Mobile renderer uses too, gives 0.37. A grid of 16 steps
linear in NdotV also missed most of the fall towards grazing.

## Change

The table holds Forward+'s environment BRDF as Forward+ reads it: its integral at its texel centres, rounded to half
floats, read with bilinear filtering and edge clamping (reproduced offline). The 16 × 16 values sit at the squares of
`i / 15` in roughness and in NdotV, and `fellow_dfg()` looks them up by the square roots: the steps crowd towards
grazing angles and smooth surfaces, where the table changes fastest.

Against Forward+'s lookup over the whole range:
* the dielectric reflection `0.98 x + 0.02 y` is off by 0.0006 on average and 0.041 at most (in the corner below
  roughness 0.06 and NdotV 0.05; 0.006 at most from roughness 0.2);
* the old table was off by 0.013 on average and 0.26 at most.

The same 256 values, two square roots more a fragment.

## Measurements

Compatibility with every option (lavapipe's Forward+ goldens):

| scene | old table | **Forward+'s** |
|---|---:|---:|
| `glossy_horizon` (new: a black floor of roughness 0.25 to the horizon) | 4.89 (18 951 px over 16) | **1.22** (0) |
| the same floor at roughness 0.15 | 3.26 | **0.81** |
| `water` | 6.79 | **5.94** |
| `water` without its screen-space reflections | 3.81 | **1.02** |

Stock Compatibility's Lazarov fit draws `glossy_horizon` 3.94 levels off.

Of the 53 base scenes measured at milestone 417 (`rain` aside, which milestone 418 changed), 27 move closer to Forward+:
`vehicle_damage` 1.16 → 0.56, `vehicle` 0.90 → 0.49, `ripples` 0.31 → 0.20, `probe_room` 0.60 → 0.50 (756 → 609
pixels over 16), `interiors` 303 → 12 pixels over 16. Nine move further, by 0.12 levels at most:
* `terrain`, `terrain_holes` and `terrain_vt` 0.09-0.12, already darker than Forward+'s;
* `soft_lights` 0.10, `snow_patches` 0.05, `lights` 0.04, the others less.
These were nearer with the brighter table for another reason, which is not this one. On average 3.13 → 3.07 levels.

The suite: 218 of 219 scenes (3 new: `glossy_horizon` in `base`, `compatibility_multiscatter` and
`compatibility_linear_sky`; 48 re-blessed in the eight Compatibility groups with the option) identical to their goldens
and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation; the release template's 1 level off in 2.3
%); the release template's other pictures identical to the editor build's; no errors; 86 minutes.

## Decision

KEEP: decision 0564's intent, Forward+'s environment BRDF, now with its integral.

## Next

The water's remaining 5.9 levels are its screen-space reflections. On Compatibility, with the environment's effects
applied in the draws, the screen texture holds tone-mapped sRGB values. The water linearizes them but cannot undo the
tone mapping, so the reflected sky is tone-mapped twice. With a linear tone mapper the water is 0.35 levels from
Forward+.

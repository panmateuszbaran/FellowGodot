# 0590 — the Compatibility renderer's omni and spot normal bias applied per pixel

Status: **KEEP** (`shadows/compatibility_pixel_normal_bias`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/shaders/scene.glsl`: the shadow coordinate recomputed in the fragment stage
  (`FELLOW_PIXEL_NORMAL_BIAS`);
* `drivers/gles3/rasterizer_scene_gles3.cpp`: the define;
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_pixel_normal_bias` group.

## Problem

`spot_shadows` (a spot light over thin casters, a box and a ball on a floor) was the furthest of the base scenes from
Forward+ outside the GI scenes: 3.12 levels with every Compatibility option. The fence's and lattice's shadow patterns
were shifted, and the ball's and box's shadows were larger and offset.

A variant with the light's `shadow_normal_bias` at 0 is 0.08 levels from Forward+'s variant. So the shadow maps, the
depth bias (decision 0572) and the filter (decision 0581) already match. The whole difference is the normal bias.

Both renderers use the same formula: the receiver moved along its normal by the bias times its distance to the light,
times one less the cosine of its angle to the light. Forward+ evaluates it per pixel. Compatibility evaluates it per
vertex and interpolates the resulting shadow coordinate ("at draw time to avoid issues with scaling non-fused
geometry"). The offset is not affine: it grows with the distance to the light, and the cosine changes across the
surface. Over a large triangle the interpolated offset is the corners', not the pixel's. `spot_shadows`' 20 m floor is
two triangles: under the light the offset was its far corners', several shadow texels too long.

## Change

`rendering/fellow/shadows/compatibility_pixel_normal_bias` (off, read at start-up) adds `FELLOW_PIXEL_NORMAL_BIAS` to
the scene shader's global defines. In an omni or spot light's pass the fragment stage computes the shadow coordinate
itself, as Forward+ does:
* the pixel's view-space position;
* the shading normal (the normal map's, as Forward+ passes it);
* the distance to the light and the angle at that pixel;
* the spot light's depth bias with decision 0572's option.

The vertex stage's coordinate is then unused. Directional lights are unchanged: their offset does not depend on the
distance, so it interpolates exactly on a flat triangle. Off, the shader is stock's after preprocessing.

## Measurements

Every base scene on Compatibility (llvmpipe) with every other Compatibility option (decision 0588's linear blending
included), against Forward+'s goldens (lavapipe), levels mean (pixels more than 16 levels off):

| scene | before | with this option |
|---|---:|---:|
| `spot_shadows` | 3.124 (7 817) | **0.082** (6) |
| `soft_lights` | 1.414 (1 049) | **1.247** (503) |
| `pos_cache` | 0.690 (2 481) | **0.619** (2 083) |
| `lights` | 0.114 (259) | **0.101** (195) |
| `ies_fog` | 0.652 (30) | **0.640** (0) |
| `ies_lights` | 0.257 (27) | **0.248** (15) |
| `light_function` | 0.592 (401) | **0.586** (384) |

* **No scene moved further**; 49 of the 60 are identical (no omni or spot shadows). The mean without the GI scenes goes
  from 0.634 to 0.575.
* **`spot_shadows`**: the fence's, lattice's, box's and ball's shadows lie where Forward+'s lie.

The suite's new `compatibility_pixel_normal_bias` group has `spot_shadows`, `soft_lights`, `lights`, `ies_lights` and
`light_function` with every Compatibility option.

No GPU here, so the cost is counted, not measured. An omni or spot light's pass computes the coordinate per pixel: a
normalize, a length, a dot product and a 4 × 4 matrix product. Stock's prefetching vertex-stage coordinate is no longer
used.

The suite: 285 of 286 scenes (5 new: the `compatibility_pixel_normal_bias` group) identical to their goldens and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged; the release
template's pictures identical to the editor build's; no errors; 89 minutes.

## Decision

KEEP, off by default as the other Compatibility options are. It changes the image of every scene with omni or spot
lights' shadows.

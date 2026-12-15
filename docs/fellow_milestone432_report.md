# FellowEngine — milestone 432 report (omni and spot normal bias per pixel on Compatibility)

Status: **FINAL** (2026-12-15). Branch `fellow/geometry`. Decision 0590. The cloud container; no GPU.

## What

Outside the GI scenes, `spot_shadows` was the base scene furthest from Forward+ on Compatibility: 3.12 levels with every
option. Its shadows were shifted and the ball's and box's were too large.

With the spot light's `shadow_normal_bias` at 0, the two renderers differ by only 0.08 levels. The shadow maps, the
depth bias and the filter already match; the normal bias is the whole difference.
* Forward+ applies the normal bias per pixel.
* Compatibility applies it per vertex and interpolates the shadow coordinate.

The offset grows with the distance to the light and changes with the surface's angle, so over a large triangle it is
the corners' offset, not the pixel's. The scene's 20 m floor is two triangles.

**The change (decision 0590):** `rendering/fellow/shadows/compatibility_pixel_normal_bias`, off by default. In an omni
or spot light's pass, the fragment stage computes the shadow coordinate itself as Forward+ does. It uses the shading
normal and the pixel's own distance and angle to the light. Directional lights are left as they are: their offset
interpolates exactly on flat triangles.

## Measurements

Every base scene, every other Compatibility option, levels from Forward+:

| scene | before | **after** |
|---|---:|---:|
| `spot_shadows` | 3.12 | **0.08** |
| `soft_lights` | 1.41 | **1.25** |
| `pos_cache` | 0.69 | **0.62** |
| `lights`, `ies_lights`, `ies_fog`, `light_function` | 0.11-0.65 | slightly closer |

No scene moved further; 49 of 60 are identical. The mean without the GI scenes went from 0.634 to 0.575.

**Cost:** not measured, no GPU. The coordinate is computed per pixel in omni and spot passes: a few vector operations
and a matrix product.

**The suite:** 285 of 286 scenes (5 new: the `compatibility_pixel_normal_bias` group) identical to their goldens and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged; the release
template's pictures identical to the editor build's; no errors; 89 minutes.

## Next

What is left of the Compatibility gap outside GI (all options on):
* `screen_light` (2.0): an area light's texture, sampled differently.
* `fire` (1.9): FellowGasVolume3D, compute only.
* `terrain_vt` (1.5): the virtual texture, compute only.
* `snow_patches` (1.4).
* `soft_lights` (1.2).
* `glossy_horizon` (1.2): a grazing sky reflection.

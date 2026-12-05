# 0474 — A sun's light function in the volumetric fog (shafts through a canopy)

Status: **KEEP** (under decision 0468's `rendering/fellow/lights/projectors_in_fog`, on; changes the image only of a
scene with a FellowLightFunction3D and volumetric fog) · Branch `fellow/geometry` · Code:
`renderer_rd/environment/fog.{h,cpp}` (the function's data in the fog's parameters, its texture repeated at binding 25),
`shaders/environment/volumetric_fog_process.glsl` (the directional light loop) · Check:
`benchmarks/tools/light_function/sun_fog.gd` (`--uniform=1`) on lavapipe; the regression suite's new scene `sun_shafts`

## Problem

Decision 0473 gave a sun a light function — a canopy's dappled shade on the ground. In fog, the light under a canopy
comes down in shafts through its gaps; Godot's volumetric fog lit its froxels with the bare sun (its shadow map aside),
so the fog glowed evenly under a canopy whose shade dappled the ground.

## Change

The fog's light pass multiplies the light function's light into the sun's in-scattering, as decision 0468 does for
omni and spot lights' projectors and under its setting: the frame's light function (the scene's colour passes' — its
plane's axes in view space, the camera's place on them) in the fog's parameters, its texture repeated with its mipmaps
(binding 25; white without one), read at a mip that matches the froxel's width to the texture's texels.

## Measurements

Lavapipe, `sun_fog.gd --uniform=1`, 640 × 360: a sun alone in fog (no surfaces, no ambient light, the linear
tonemapper) with a uniform light function of half its light (0.503 in 8-bit sRGB): the fog with the setting on over the
fog with it off, 0.5022 over 25 680 pixels, the worst pixel 1 % off. The lab's canopy (a seamless cellular noise
through a ramp): off, the fog glows evenly over the dappled floor; on, its light comes down in shafts through the gaps.

The regression suite's new scene `sun_shafts` (base): the canopy, a few trunks, a floor, fog; the same picture in two
runs. The whole suite with the release template: 70 of 70 as their goldens.

RTX (job m323a, milestone 323): from the osteria's door with the sun's clouds, the fog's light function on 9.59 ms a
frame, off 9.60: nothing measurable.

## Decision

KEEP, on (with decision 0468's setting): a canopy's shade and its shafts agree. Not done: the GI's sun light.

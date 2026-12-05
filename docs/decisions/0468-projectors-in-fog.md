# 0468 — Lights' projectors in the volumetric fog (IES profiles' beams)

Status: **KEEP** (`rendering/fellow/lights/projectors_in_fog`, on; changes the image of a scene with a light's projector
and volumetric fog) · Branch `fellow/geometry` · Code: `servers/rendering/fellow_settings*.{h,cpp}`,
`renderer_rd/environment/fog.{h,cpp}` (the decal atlas bound to the fog's light pass, binding 24; the setting in its
parameters), `shaders/environment/volumetric_fog_process.glsl` (`fellow_fog_projector_omni()`,
`fellow_fog_projector_spot()`) · Check: `benchmarks/tools/ies/ies_fog.gd` (`--halves=omni|spot`) on lavapipe; the
regression suite's new scene `ies_fog`

## Problem

Decision 0467 gave omni and spot lights IES profiles through their projectors, on surfaces. Godot's volumetric fog
lights its froxels with the same lights and ignores their projectors: a downlight whose profile cuts its beam at 35
degrees lit the fog round it as a bare bulb would — a glowing ball where the floor shows a cone — and a gobo's pattern
never reached the fog. In a hazy room the beams are what one sees of a luminaire.

## Change

`rendering/fellow/lights/projectors_in_fog` (on; read every frame): the fog's light pass (the density pass, where
Godot lights the froxels) multiplies an omni or spot light's light by its projector in the froxel's direction, read as
the opaque pass reads it — an omni light's dual paraboloid through its shadow matrix, a spot light's frustum — from the
decal atlas's sRGB view (bound as the fog's binding 24 and its sets made again when the atlas grows), at its first mip.
Lights without a projector skip it (their projector rectangle is zero). Decision 0467 fills a projector's matrix
without the light's shadow, so the fog's beams need no shadow either. Off, or FellowEngine off: stock's fog.

## Measurements

Lavapipe, `ies_fog.gd --halves`: one light alone in the fog at the camera's height (no surfaces, the linear tonemapper),
its profile half its peak below the light's horizontal plane and its peak above (an omni light's by the vertical angle;
a spot light pointing away from the camera, by its planes C180-C360). Every view ray under the horizon stays under the
light's plane, so its fog should be half its fog with the setting off, and over it the same; 640 × 360, the rows more
than 8 % of the height from the horizon, pixels at least 5 % of the brightest:

| light | under the horizon: on / off | worst pixel | over: on / off | worst pixel |
|---|---|---|---|---|
| omni | 0.507 (0.503 expected: 0.5 in 8-bit sRGB) | 4.0 % | 0.995 | 4.5 % |
| spot | 0.505 | 2.7 % | 1.004 | 3.9 % |

The worst pixels are froxels that straddle the light's plane (the fog's cells are tens of centimetres deep there) and
the pictures' 8 bits. The lab's scene (`ies_fog.gd`): with the setting off the downlight's fog is a ball of light
filling the room while its floor shows a cone; on, its beam is the profile's cone with its faint uplight, and the spot
light's beam the wall-washer's asymmetric throw.

The regression suite's new scene `ies_fog` (base; the setting on by default): the two lights' beams over a floor. The
whole suite with the release template: 65 of 65 as their goldens.

RTX (job m323a, milestone 323): the osteria's six profiled lights with the fog's and the GI's projectors 9.54 ms a
frame, without them 9.51: nothing above the measure's floor: the same frame from the door with nothing in it using
milestones 315-324, 9.29 ms with m313a's build and 9.45 with this one.

## Decision

KEEP, on: a light's beam in the fog is the shape its light has on surfaces. On by default as decisions 0453 and 0456
(the image closer to what it stands for); scenes without a projector, or without volumetric fog, are as before. Not
done: SDFGI's and VoxelGI's light (their own light passes) still ignore projectors.

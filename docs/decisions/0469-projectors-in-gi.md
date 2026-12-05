# 0469 — Lights' projectors in the global illumination (SDFGI, VoxelGI)

Status: **KEEP** (`rendering/fellow/lights/projectors_in_gi`, on; changes the image of a scene with a light's projector
and SDFGI or VoxelGI) · Branch `fellow/geometry` · Code: `servers/rendering/fellow_settings*.{h,cpp}`,
`renderer_rd/environment/gi.cpp` (`_fellow_gi_projector()`: the projector in the lights' area fields; the decal atlas at
the light passes' set 1), `shaders/fellow_projector_inc.glsl` (`fellow_gi_projector()`),
`shaders/environment/sdfgi_direct_light.glsl`, `shaders/environment/voxel_gi.glsl` · Check:
`benchmarks/tools/ies/ies_gi.gd` with `ies_gi_compare.py` on lavapipe; the regression suite's new scene `ies_gi`

## Problem

Decisions 0467 and 0468 gave a light's projector — an IES profile's — to its light on surfaces and in the volumetric
fog. Godot's global illumination lights its own cells, SDFGI's cascades and VoxelGI's octree, with the same lights and
without their projectors: the bounce light of a downlight whose profile sends half its light up and half down, or of a
wall-washer that throws its light at a wall, was a bare bulb's. A profiled light lit a room's walls one way and its
bounces another — the bounce light too bright wherever the profile is dark.

## Change

`rendering/fellow/lights/projectors_in_gi` (on): SDFGI's direct-light pass (its dynamic lights every frame, its static
lights when a cascade is lit again) and VoxelGI's light passes (the probe's cells, its dynamic objects) multiply an omni
or spot light's light by its projector in the cell's direction, read as the opaque pass reads it (an omni light's dual
paraboloid, a spot light's frustum) from the decal atlas, bound at the passes' set 1 beside the area lights' atlas. The
passes have no light matrices: the light's +X and +Y axes in the pass's space (orthonormalized; +Z their cross
product), a spot light's tan(angle) and the projector's rectangle travel in the area-light fields omni and spot lights
leave unused, one of them the flag (0: no projector, written for every light). VoxelGI's axes are carried into its
probe's space, whose cells are cubic. Off, or FellowEngine off: stock's GI.

## Measurements

Lavapipe, `ies_gi.gd`: a room of a floor and three walls 2 m high (albedo 0.8), an omni light or a spot light pointing
down 3 m over it — every surface under the light's horizontal plane — lit through SDFGI or a baked VoxelGI, no ambient
light, the linear tonemapper. The light's profile is half its peak below its plane: with the GI following it the whole
picture is half the picture without the profile (0.503 in 8-bit sRGB); with stock's GI only the direct light is.
640 × 360, the ratio to the picture without the profile over the lit pixels:

| GI | light | GI off: mean (5th-95th percentile) | **GI on** |
|---|---|---|---|
| SDFGI | omni | 0.568 (0.512-0.641) | **0.502 (0.495-0.509)** |
| SDFGI | spot | 0.616 (0.515-0.782) | **0.502 (0.497-0.507)** |
| VoxelGI | omni | 0.700 (0.617-0.789) | **0.501 (0.490-0.511)** |
| VoxelGI | spot | 0.634 (0.559-0.711) | **0.502 (0.486-0.510)** |

The regression suite's new scene `ies_gi` (base): a room with a red wall lit through SDFGI by the downlight's profile
on an omni light near it (its scallop) and the wall-washer's on a spot light pointing down (its throw on the white wall
opposite); the same picture in two runs. The suite's wall-washer profile (`make_profiles.py`) made consistent at its
nadir (its planes had given the nadir each its own intensity, which no luminaire does: a pinched point under the
light): `ies_lights` and `ies_fog` blessed again with it, looked at — the same scenes, the floors under the wall-washers
a little brighter, no pinch. The whole suite with the release template: 66 of 66 as their goldens.

RTX (job m323a, milestone 323): the osteria's six profiled lights with the fog's and the GI's projectors 9.54 ms a
frame, without them 9.51: nothing above the measure's floor: the same frame from the door with nothing in it using
milestones 315-324, 9.29 ms with m313a's build and 9.45 with this one.

## Decision

KEEP, on (as decision 0468): a profiled light's bounce light is its light's. Scenes without a projector are as before.
Not done: the light's projector in a LightmapGI's bake (its baker's own light list).

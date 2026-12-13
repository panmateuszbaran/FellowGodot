# 0570 — omni and spot lights in the volumetric fog on Compatibility

Status: **KEEP** (part of `post/volumetric_fog/compatibility`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/effects/fellow_volumetric_fog.{h,cpp}`, `drivers/gles3/shaders/effects/fellow_volumetric_fog.glsl`: the
  lights in the density pass, a light pass each for the shadowed ones;
* `drivers/gles3/rasterizer_scene_gles3.cpp`: the lights' fog energies and shadows marked in their padding, the list of
  shadowed lights.

Check: the regression suite's `compatibility_fog` group (`ies_fog`).

## Problem

Decision 0568 put the environment's volumetric fog on Compatibility with the directional lights only. Forward+ lights its
fog with the omni and spot lights too, each with its fog energy, its shadow and its projector (an IES profile or a
FellowLightFunction3D, decision 0468). Without them a lamp in the fog throws no cone. `ies_fog` (two IES spot lights in
fog over a floor) stayed 7.6 levels from Forward+, its plumes missing.

## Change

The fog's density pass reads the omni and spot lights from the scene's own light blocks: the same buffers the opaque
pass reads, bound on the fog shader's blocks. A light that lights the fog gets Forward+'s terms:
* its range's attenuation;
* a spot light's cone (Forward+'s formula, with its spot attenuation);
* its projector from decision 0556's array, read at the base level as Forward+'s fog reads its atlas;
* the phase (Henyey–Greenstein);
* its fog energy.

Compatibility binds a positional light's shadow texture one at a time: a cube map for an omni light, a 2D map for a spot
light, each in a texture of its own. The lights split into two groups:
* **Lights with a shadow this frame** (the first sixteen) are added in a pass each over the atlas, before the filter.
  Each pass reads the atlas, adds the light's in-scattering times its shadow (the scene's comparison at the point, with
  its shadow opacity), and writes the other atlas.
* **Every other omni and spot light** is summed in the density pass.

`_setup_lights` marks each light in the blocks' padding, which the scene shader does not read:
* its fog energy;
* whether its shadow is in the fog through its own pass;
* its shadow's index.

Area lights are not in the fog yet.

## Measurements

Compatibility on llvmpipe against Forward+'s golden on lavapipe, with every Compatibility option on:

| scene | decision 0568 | **with the lights** |
|---|---:|---:|
| `ies_fog` | 7.621 (19 134 pixels over 16) | **0.865** (30) |

The plumes of the two IES profiles stand in the fog as on Forward+. The fog in front of the cube lights it as there. The
rest is in the plumes' tops and the cube's edges.

On the RTX (milestone 412's check, a Windows build): `ies_fog` 7.68 → 0.94 levels from the RTX's own Forward+ picture,
0.15 from the cloud's; the other 78 Compatibility pictures as with milestone 412's build.

Cost on the RTX at 1080p, every Compatibility option on: 0.26 ms in FellowBench's `lights` (240 omni and spot lights;
the blocks hold 32 of each kind), 0.005 ms in `blend` (none).

The suite: 180 scenes, 179 identical to their goldens (`compatibility_fog/ies_fog` re-blessed) and `gi_cover` 1 level
off in 0.08 % of its pixels (SDFGI's known variation); the release template's pictures identical to the editor build's;
no errors; 65 minutes.

## Decision

KEEP, as part of the fog option.

Rejected: the shadowed lights' textures bound together in the density pass. Their count would come out of the fragment
stage's sixteen units, and GLSL ES 3.00 indexes sampler arrays only with constants.

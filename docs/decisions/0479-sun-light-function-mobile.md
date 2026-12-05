# 0479 — A sun's light function in the Mobile renderer

Status: **KEEP** (a node that does nothing unless a scene contains it) · Branch `fellow/geometry` · Code:
`storage_rd/light_storage.{h,cpp}` (DirectionalLightData's `fellow_lf_x`, `fellow_lf_y`, `fellow_lf_params`),
`shaders/light_data_inc.glsl`, `forward_mobile/render_forward_mobile.cpp` (the texture at the render pass set's binding
25), `shaders/forward_mobile/scene_forward_mobile{,_inc}.glsl` (the fragment's directional loop) · Check:
`benchmarks/tools/light_function/sun_function.gd --rendering-method mobile` on lavapipe; the regression suite

## Problem

Decision 0473's `FellowLightFunction3D` shaped a sun's light in Forward+ only: its plane and strength in Forward+'s own
scene data, its texture in Forward+'s pass. The Mobile renderer (FellowEngine's Android builds, low-end desktops) drew
the sun as if the node were not there — a canopy's dappled shade gone.

## Change

The light's function goes into its own entry of the directional lights' buffer (which both renderers read): the
plane's axes in view space over the tile's size with the camera's place, and the strength (0 for every other light).
The Mobile renderer's render pass set carries the function's texture (white without one, binding 25), and its fragment
directional loop multiplies the light by the texture at the pixel's place, as Forward+'s does. Not its per-vertex
lighting (a sun's shade across a triangle would not show) nor the Compatibility renderer.

## Measurements

Lavapipe, `sun_function.gd` at 512 × 512 with `--rendering-method mobile` (a sun straight down through a known 64 × 64
pattern over a white floor, the floor with the function over the floor without it against the texture sampled by
hand):

| | mean error, shares of the light | largest |
|---|---|---|
| the build before (Mobile: no function) | 0.683 | 0.981 |
| **this build, Mobile** | **0.0031** | **0.0135** |
| this build, Mobile, the texture a SubViewport | 0.0031 | 0.0135 |
| Forward+ (decision 0473) | 0.0019 | 0.0107 |

Scrolling 0.5 m/s: 0.253 m between frames 60 and 90 (0.25 expected), as Forward+. Mobile's errors a little larger
(its half-precision lighting). The image regression suite with the release template (no Mobile scenes; the directional
lights' buffer 48 bytes longer a light in every renderer): 71 of 71 as their goldens (`gi_cover` within its known one level).

## Decision

KEEP: the node works in both RenderingDevice renderers.

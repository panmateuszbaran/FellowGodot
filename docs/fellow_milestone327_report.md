# FellowEngine — milestone 327 report (a sun's light function in the Mobile renderer)

Status: **FINAL** (2026-12-05). Branch `fellow/geometry`. Decision 0479. In the cloud (lavapipe): the GPU paused (the
owner).

Decision 0473's `FellowLightFunction3D` (a canopy's dappled shade, clouds' shadows) worked in Forward+ only; the Mobile
renderer — FellowEngine's Android builds — drew the bare sun.

* **Decision 0479**: the function's plane and strength in the light's own entry of the directional lights' buffer
  (both renderers read it), its texture in Mobile's render pass set, multiplied into the fragment's directional light
  as Forward+ does. Not Mobile's per-vertex lighting, not the Compatibility renderer.

## Checks

* Lavapipe, `benchmarks/tools/light_function/sun_function.gd --rendering-method mobile` against the texture sampled by
  hand: mean error 0.683 (the build before) → 0.0031 of the light, the largest 0.0135 (Forward+ 0.0019, 0.0107); the
  same from a SubViewport; scrolling 0.253 m where 0.25 m expected.
* The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one level).

## Next

1. When the GPU may be used: decision 0463's experiment 23 again (the local maps' lookup compiled, never run), to tell
   the lookup's work from its code's weight on the colour shader.
2. A gap analysis after milestone 327: the light-function and local-lights work closed; the areas not worked on since
   m293 (GI's thin geometry and small rooms, hair as strands by default, vegetation near the camera).

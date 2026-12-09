# 0516 — A light function freed with its light

Status: **KEEP** (a fix) · Branch `fellow/geometry` · Code: `servers/rendering/renderer_rd/storage_rd/light_storage.h`
(`fellow_light_function_index()`, `fellow_light_function_texture()`) · Check: `benchmarks/tools/light_function/freed.gd`,
the editor check

## Problem

The editor check (milestone 358) logged 18 errors, the same with milestone 357's build: "Texture (binding: 65, index 0)
is not a valid texture", the uniform set not made, a draw without it. Binding 65 is decision 0473's light function. The
check's warnings test puts a sun with a `FellowLightFunction3D` and a `GradientTexture2D` under a node and frees the
node two frames later — the light, the light function and its texture together.

`LightStorage::update_light_buffers()` finds the frame's light function and keeps its texture until the next frame's
call. The passes drawn before that call in the next frame — the sun's shadows among them — made their uniform sets
with the texture of the frame before, freed in between.

## Change

The light storage's two accessors give "none" (index −1, no texture) while the kept texture is no longer a valid
texture of the rendering device; every user (Forward+'s passes and scene data, Mobile's, the volumetric fog) already
falls back to white for none. A valid texture is answered as before.

## Measurements

* `freed.gd` (lavapipe, Forward+): milestone 358's build logs 4 errors after the free (the texture, the uniform set,
  the set missing, the draw); this one none. Mobile: none with either.
* The editor check: no failures, 1 error in its log (the audio driver's, on a machine without sound) against 18 with
  milestone 358's build.
* The regression suite's light scenes (`light_function`, `sun_function`, `sun_shafts`, `sun_gi`, `ies_fog`, `ies_gi`,
  `ies_lights`, `lights`, `shadows`): the nine pictures identical to their goldens.

## Decision

KEEP.

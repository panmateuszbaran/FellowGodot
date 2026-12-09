# 0522 — The wind on the Compatibility renderer

Status: **KEEP** (the same node-gated behaviour as the other renderers') · Branch `fellow/geometry` · Code:
`servers/rendering/fellow_compatibility_wind.{h,cpp}` (new: the wind and the pushers kept for the Compatibility
renderer), `drivers/gles3/shaders/scene.glsl` (the block, the gusts, the displacement), `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`
(binding 15, texture unit −12; the shadows' material), `drivers/gles3/storage/material_storage.{h,cpp}` (the render
mode's define and flag), `forward_mobile/scene_shader_forward_mobile.{h,cpp}` (the shadows' material),
`servers/rendering/renderer_rd/shaders/fellow_wind_inc.glsl` (the textures' reads as macros),
`modules/fellow_fluid/fellow_wind_3d.cpp`, `fellow_foliage_pusher_3d.cpp` · Check: `foliage_push.gd` with
`--rendering-driver opengl3 --rendering-method gl_compatibility`, the regression suite

## Problem

Since decision 0521 the plants of FellowEngine's wind sway, part round a pusher and lie down where one trampled on both
RenderingDevice renderers; the Compatibility renderer — the web's only renderer, and OpenGL 3.3 machines' — compiled
the materials' `WIND_*` values and drew the plants still. A prototype of the kit with grass exported to the web would
lose its meadow's life, and a pusher warned that it did nothing.

The wind's state lives in `RendererRD::FellowWeather`, which the Compatibility renderer does not have; the gusts and
the sway are computed in the vertex shader from a block and the gusts' texture; the trampling is pressed into its
texture by a compute kernel (OpenGL 3.3 and WebGL 2 have none).

## Change

* `FellowCompatibilityWind` (servers/rendering): the wind and the pushers, this frame's and the previous one's, and the
  block made from them as `FellowWeather` makes its own (the wind's part of `FellowWeatherData`, then the pushers'
  tail). `FellowWind3D` and `FellowFoliagePusher3D` hand their state to it on the render thread when there is no
  `FellowWeather` (the gusts as the RenderingServer's texture).
* The Compatibility scene shader, for materials with the render mode `fellow_wind` (`FELLOW_WIND_USED`): the block
  (binding 15), the gusts' texture (unit −12, linear, repeating) and the same `fellow_wind_inc.glsl` as the other
  renderers — its two texture reads are now macros, the RenderingDevice renderers' by default (the same text after
  preprocessing), the gusts' here and no trampled cell. The displacement and the stem's tilt of the normal are added
  after the transform as on Mobile; the motion vectors' pass (OpenXR's) passes the previous frame's wind.
* The renderer fills the block when it changes and binds it and the gusts before the shadow passes and the scene's
  (zeros and a white texture without a wind).
* `FellowFoliagePusher3D`'s warning on Compatibility only for `trample` (pushed aside, not trampled).
* **A fix on Mobile too (decision 0521's)**: both renderers draw the shadows of an opaque, back-face-culled material
  that does not write `VERTEX` with a shared default material; a `fellow_wind` material was such a material, so the
  shadows of bushes and trees stood still — and a pushed bush was darkened by the shadow of where it stood
  (Compatibility's meadow showed it as a bowl). The render mode now counts as writing `VERTEX` there, as on Forward+
  (decision 0125).

## Measurements

lavapipe and llvmpipe (Mesa's OpenGL 4.5 on the CPU), `foliage_push.gd --rendering-driver opengl3
--rendering-method gl_compatibility`, the meadow of grass clumps, a ball rolling through it:

* **The wind** (6 m/s): 37 % of the meadow's pixels move between 1.6 and 3.5 s (3.7 % before: the ball alone; Mobile
  38 %).
* **A pusher** (1 m wide): the plants part round the ball and stand up behind it; the region the pusher changes, from
  above, spans the same pixels as Forward+'s (at 1.2 s columns 148-215 against 133-210, at 3.0 s 243-297 against
  239-292; the renderers' lighting differs).
* **Trampling** (`trample` 1): the picture identical to the pusher's alone, no error (the stamps counted, not drawn).
* **Without a wind or pushers**: scenes without wind materials identical to milestone 364's build; the meadow, whose
  grass has the render mode, differs in 219 of 129 600 pixels from the side (by at most 11 levels) and 179 from above (all
  but three by one level, those three at a blade's edge or its shadow). The OpenGL compiler rounds the unchanged code
  around the wind's slightly differently: the same counts with the whole computation behind a uniform branch, with the
  application behind a per-vertex one and with the textures unbound, each tried. Mobile's SPIR-V on lavapipe was
  exact. Stock scenes have no such material: the rule that FellowEngine leaves stock frames alone holds.
* The regression suite: Forward+'s `meadow`, `materials`, `instances`, `terrain`, `hair_strands`, `lights`,
  `weathering`, `rain`, `snow` identical to their goldens after the include's macros; a new group `compatibility`
  renders `meadow` with the Compatibility renderer (blessed, looked at: the grass and bushes bent, the bush beside the
  standing ball pushed aside whole); `mobile/meadow` re-blessed for the fix (68 pixels: the bushes' and the tree's
  shadows).

## Decision

KEEP.

## Not done

* The trampling on Compatibility (stamps drawn into a texture by a fragment shader would do it without compute) — decision
  0525 did.
* The sheen, as on Mobile (decision 0523 added it to both).
* MultiMesh culling by the wind's reach (Forward+'s per-instance culling; here the MultiMesh's whole box, as on
  Mobile).
* The web export itself (Emscripten, not installed here).

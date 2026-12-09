# 0525 — Trampled plants on the Compatibility renderer

Status: **KEEP** (`FellowFoliagePusher3D.trample`, as on the other renderers) · Branch `fellow/geometry` · Code:
`drivers/gles3/effects/fellow_trample.{h,cpp}` and `drivers/gles3/shaders/effects/fellow_trample.glsl` (new),
`drivers/gles3/rasterizer_scene_gles3.{h,cpp}`, `drivers/gles3/shaders/scene.glsl`,
`servers/rendering/fellow_compatibility_wind.{h,cpp}`, `modules/fellow_fluid/fellow_foliage_pusher_3d.cpp` · Check:
`foliage_push.gd --trample=1 --rendering-method gl_compatibility`

## Problem

Decision 0522 brought the wind and the pushers to Compatibility without decision 0520's trampling, which a compute
kernel presses into a texture: OpenGL 3.3 and WebGL 2 have no compute shaders. The kit's player and balls trample
(decision 0520), so a web export of a kit game with grass lost its paths.

## Change

* `GLES3::FellowTrample`: the kernel's code as a fragment shader over the whole 256 × 256 texture — each texel the cell
  of the stamps' 256-cell window it stands for, the same test against up to 64 stamps (a uniform array), drawn from
  one RGBA32F texture into the other and the two swapped (a texel's new value needs only its old one). Made, and its
  shader compiled, when a pusher with `trample` enters the tree; where the GPU cannot draw into float textures
  (OpenGL ES without `EXT_color_buffer_float`) the plants are only pushed aside, as before.
* `FellowCompatibilityWind` queues the stamps the pushers give (at most 1024); the renderer presses them in at the
  scene's start, before its framebuffers, and keeps the plants lying down until the recovery after the last stamp.
* The scene shader reads the texture (unit −13) through `fellow_wind_inc.glsl`'s macro, the block's `trample` on while
  any lie down; the wind's computation skipped only while nothing blows, pushes or lies down.
* `FellowFoliagePusher3D`'s Compatibility warning about trampling removed.

## Measurements

llvmpipe, `foliage_push.gd`: a ball rolling 3.6 m through the meadow, `trample` 1, recovery 6 s, from above against
the same run without trampling (columns where more than five pixels differ by over 8 levels):

| time | Compatibility | Forward+ (lavapipe) |
|---|---|---|
| 2.0 s, rolling | its path so far | the same columns (59-272 against 60-276 over 24 levels) |
| 3.5 s, 1.1 s after it stopped | columns 66-293 | 62-297 |
| 6.0 s | the oldest stretch stood up: 102-291 | 89-292 |
| 10.0 s | none (identical to the run without) | none |

A soak (`--motion=circle`): eight balls trampling circles through the meadow in a 4 m/s wind for 3 minutes of game
time at 30 fps, 14 392 stamps pressed in. There were no errors. Objects (1 607) and video memory stayed flat. Process
memory grew 0.12 MiB from 10 s to 170 s, which is the check's own growing list of frame times.

Without trampling the pictures are identical to milestone 367's build. The regression suite's `meadow` identical on
the three renderers. The kit's example and square play through on Compatibility (the player tramples). The frame's
time on llvmpipe with trampling 355 against 341 ms (the stamping and the reads; noise of that order).

## Decision

KEEP.

## Not done

* The cost on a phone's GPU (64 stamp tests per texel of a 256 × 256 pass, a frame a stamp batch is given).

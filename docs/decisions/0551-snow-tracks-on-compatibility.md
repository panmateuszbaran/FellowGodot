# 0551 — the snow's tracks on the Compatibility renderer

Status: **KEEP** · Branch `fellow/geometry` · Code: `drivers/gles3/effects/fellow_snow_tracks.{h,cpp}` and
`drivers/gles3/shaders/effects/fellow_snow_tracks.glsl` (new), `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`,
`drivers/gles3/shaders/scene.glsl`, `servers/rendering/fellow_compatibility_wind.{h,cpp}`,
`modules/fellow_fluid/fellow_rain_3d.{h,cpp}`, `fellow_snow_tracker_3d.cpp` · Check: the regression suite
(`base/snow_tracks`, `compatibility/snow_tracks`, `compatibility_units/snow_tracks` new)

## Problem

On Forward+ and Mobile, `FellowSnowTracker3D`s and `FellowRain3D.stamp()` press tracks into the snow (decision 0130). A
compute kernel (`fellow_snow_tracks.glsl`) keeps them in a world-anchored texture that wraps around the camera:
* it presses capsules in, with a rim pushed up beside them;
* it presses a tracker's footprints only where the tracker touches the scene's top;
* it lets the falling snow fill the tracks back;
* it starts cells as fresh snow when the window moves.

Decision 0548 brought the snow itself to the Compatibility renderer, but without tracks. Its warnings said so.

## Change

* **The kernel as a pass** (`GLES3::FellowSnowTracks`). A full-screen triangle over the texture (R16F, as the kernel's,
  linear and wrapping) is ping-ponged between two textures. Every texel finds the cell it holds in the window. It
  starts again as fresh snow if it held another cell before the window moved. The refill fills it back, then the
  stamps press in.
* **The stamps** go in batches of 64 per pass, as uniforms, because a fragment stage's uniforms hold no more.
* **Trackers' contact.** The trackers' contact test reads the rain's heightfield through a nearest sampler object
  bound only for the pass, interpolated in the shader.
* **Whole-texture passes.** The pass covers the whole texture, where the kernel dispatches only the strips the window
  entered and the stamps' bounds. A frame with nothing to do (no stamp, no refill, the window where it was) runs none.
* **The work** travels from the rain node to the renderer through `FellowCompatibilityWind`: the window's centre and
  size, the cell, the refill, and the stamps. These are the same bytes it gives its kernel, accumulated until the
  renderer takes them, at most 1024 stamps.
* **Reading it.** Wet materials read the tracks on the fifth unit from the top (`texunit:-1029`) with decision 0548's
  `FELLOW_WX_TRACKS` macros. A draw now needs three free fragment units beside its textures and stock's samplers. The
  block's tracks window is filled as Forward+'s.
* **The warnings** of `FellowRain3D` and `FellowSnowTracker3D` about tracks on Compatibility are gone. Without float
  colour targets (`EXT_color_buffer_float`) the snow lies without tracks, as the ripples' puddles lie still.

## Measurements

`snow_tracks` (new): deep snow on dark stone, lit dimly by a colour ambient so that Compatibility's brighter lighting
(stock's) does not clip it, a tracker walked 4.8 m across it, and a groove pressed with `stamp()`. Each renderer's
track effect is its picture less the same scene with `tracks` off, on llvmpipe and lavapipe:

| | Forward+ | Compatibility |
|---|---:|---:|
| pixels the tracks change by more than 2 levels | 3 606 | 3 737 |
| of Forward+'s, also changed on Compatibility | — | **3 579** (99 %) |
| correlation of the two effects (luminance) | — | **0.998** |

* The grooves, their walls and rims, and the tracker's trail are the same.
* With 16 texture units `snow_tracks` is drawn as with the driver's units.
* **The whole suite:** 122 scenes (`base/snow_tracks`, `compatibility/snow_tracks` and `compatibility_units/snow_tracks`
  new), 121 identical, `base/gi_cover` 1 level off in 2.2 % of its pixels, within its tolerance of 1 level; the twelve
  scenes of `compatibility_units` equal to `compatibility`'s; 29 minutes.

**The cost is not measured** (no GPU). A pass touches every texel of the window (2048 x 2048 by default: 4 million
 texels) and tests it
against each stamp, where the kernel touches the stamps' bounds alone. It runs each frame a tracker walks.

## Decision

KEEP. Footprints in the snow now show on the web's renderer.

Not done: passes limited to the stamps' rectangles. That needs a copy of the rest of the texture to its other half, or
a texture read and written in place, which OpenGL ES forbids. Wait for a phone's measurement.

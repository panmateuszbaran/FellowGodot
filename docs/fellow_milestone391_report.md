# FellowEngine — milestone 391 report (the weather on surfaces on Compatibility)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0548. The cloud container; no GPU.

## What

The Compatibility renderer serves the web and older phones. Under a `FellowRain3D` it used to draw rain over a dry
street and flakes over bare ground. It now draws the weather on surfaces with Forward+'s and Mobile's code:
* surfaces wet and darker, glossy;
* puddles that mirror the sky, freezing to ice;
* drying in patches;
* hoarfrost and slush;
* thin snow in patches, deep snow covering what faces up;
* all of it dry under a roof (the rain's heightfield) and slanted with the wind.

How:
* **One copy of the code.** The shared include's texture reads and view matrices are now macros. Compatibility
  defines its own; the RenderingDevice renderers' are the old expressions.
* **The puddles' noise is computed in the shader.** Forward+ reads it from a texture that a compute kernel writes. This
  is the same value noise, with its mip levels imitated as a contrast falling with distance. It needs no sampler.
* **The heightfield** sits on decision 0547's unit above the stage's limit. It is read through a nearest sampler object
  and interpolated in the shader, because OpenGL ES cannot filter a float depth texture.
* **Which materials.** Lit opaque materials are compiled with the weather from the first rain node on. A draw stays dry
  if its textures and stock's samplers leave no unit for the heightfield's.

Still missing on Compatibility: the ripples and the snow's tracks (compute kernels), and the weathering.

## Checks

Each renderer's weather effect (its picture with the rain node, less with the fluids off), against Forward+'s effect:

| scene | before | after |
|---|---:|---:|
| `rain`: wet street, puddles, a roof | 25.741 | **8.971** |
| `snow_patches` (new): thin snow and hoarfrost on dark stone | 80.843 | **9.690** |

* **The bare patches** in `snow_patches` lie where Forward+'s do, with the same shapes: the computed noise matches the
  texture's.
* **What remains** is Compatibility's brighter lighting, which is stock's. Its snow saturates to white, and its dry
  ground in `snow` is already white, so that scene cannot show the change.
* With 16 texture units (`compatibility_units`) both scenes are drawn pixel for pixel as with the driver's units.
* The whole suite: 111 scenes (`base/snow_patches`, `compatibility/rain`, `compatibility/snow_patches` and the same two
  in `compatibility_units` new), 110 identical, `base/gi_cover` 1 level off in 1.05 % of its pixels, within its known
  tolerance; Forward+ and Mobile exact after the include's macros; 27 minutes.
* The cost is not measured (no GPU). The noise costs four hashes per lookup, up to 11 lookups in thin snow.

## Next

* The ripples as a fragment pass on Compatibility (a half-float target; WebGL 2 needs `EXT_color_buffer_float`).
* The terrain on a 16-unit device (milestone 390's finding): its material reading only the layer textures it has.

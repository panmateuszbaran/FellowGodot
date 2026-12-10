# 0548 — the weather on surfaces on the Compatibility renderer

Status: **KEEP** · Branch `fellow/geometry` · Code: `drivers/gles3/shaders/scene.glsl` (the specialization
`FELLOW_WETNESS`, the noise and the heightfield's reads), `drivers/gles3/shaders/fellow_weather_block_inc.glsl` (new),
`drivers/gles3/rasterizer_scene_gles3.{h,cpp}`, `drivers/gles3/storage/material_storage.{h,cpp}`,
`drivers/gles3/storage/particles_storage.{h,cpp}`, `servers/rendering/fellow_compatibility_wind.{h,cpp}` (the state),
`servers/rendering/renderer_rd/shaders/fellow_weather_surface_inc.glsl` (its reads as macros),
`modules/fellow_fluid/fellow_rain_3d.cpp` · Check: the regression suite (`base/snow_patches`,
`compatibility/rain`, `compatibility/snow_patches` and the same two in `compatibility_units`, new)

## Problem

On Forward+ (decisions 0124, 0128, 0136-0140) and Mobile (0530), a `FellowRain3D` changes what opaque materials look
like:
* the rain wets surfaces, fills puddles and ripples them;
* the ground stays dry under shelter, and the rain slants with the wind;
* snow lies on what faces up, in patches while thin, with tracks;
* hoarfrost, ice and slush.

The Compatibility renderer, which the web and older phones use, drew the drops over a dry street and the flakes over
bare
ground. Its warning said so.

Compatibility has no RenderingDevice. Two of the textures these effects read come from compute kernels:
* the ripple texture, whose alpha is also the noise that shapes puddles, drying patches, snow patches and frost;
* the snow's tracks.

The third, the rain's heightfield, is a particles collision heightfield. Compatibility renders those too. The m377 gap
analysis also counted samplers: three more would have left a 16-unit device no room for a material's textures.
Decision 0547 has since moved FellowEngine's samplers above a stage's limit.

## Change

* **The same code.** `fellow_weather_surface_inc.glsl` puts its texture reads and the view's matrices behind macros
  (`FELLOW_WX_NOISE`, `FELLOW_WX_OCCLUSION`, `FELLOW_WX_INV_VIEW` and others). The RenderingDevice renderers'
  definitions are its old expressions. The weathering (decision 0332) sits behind `FELLOW_WX_NO_WEATHERING`. A local
  named `packed` became `packed_snow`: `packed` is a reserved word in OpenGL's GLSL.
* **Compatibility's reads:**
  * **The noise is computed, not read.** It is `fellow_rain.glsl`'s value noise: the same hash, a 16 x 16 lattice
    over the unit square, tiling. The ripple texture's mip levels become the noise's contrast falling toward its mean
    (0.4955). Each level's contrast was measured over the 256 x 256 texture's 2 x 2 means: 1, 0.996, 0.982, 0.927,
    0.619, 0.444, 0.243, 0.116, 0. This takes no sampler.
  * **The heightfield** is read on the third unit from the top (`texunit:-1027`). It is a 32-bit depth texture, which
    OpenGL ES cannot filter, so it is read through a nearest sampler object and interpolated in the shader.
  * **No ripples and no tracks.**
* **The state.** `FellowRain3D` hands its state to `FellowCompatibilityWind` when there is no RenderingDevice. That is
  the same state it gives `RendererRD::FellowWeather`: wetness, puddles, snow, frost, ice, drying patches, slush, the
  slant, and the heightfield. The wind's block (`fellow_weather_block_inc.glsl`, now declared by both stages) carries
  the surfaces' part, filled as Forward+ fills its own.
* **Which draws.** Opaque colour passes draw lit materials with the specialization `FELLOW_WETNESS` (bit 30): every
  light's pass, as each one draws the material again. Following decision 0161's stable bits, this starts from the
  first rain node on, so materials do not compile again each time the rain starts. A draw is left out when its
  material's textures, stock's samplers in that draw and the heightfield's would exceed the fragment stage's units.
  Stock's samplers there are the radiance, shadows, lightmap, reflection probes, the area lights' tables and screen
  textures.
* **The wetness is applied** after the material's code, on its linear albedo, before the wind's sheen, as on Mobile.
* **The warnings** of `FellowRain3D` and `FellowSnowTracker3D` now name what is missing: the ripples and the tracks.

## Measurements

All on llvmpipe (Compatibility) against Forward+ on lavapipe, 512 x 288. The renderers differ before any weather:
Compatibility draws the same dry scene brighter (stock's difference, the m368 gap analysis). Two numbers are given:
* **against the golden:** the whole picture against Forward+'s;
* **the effects apart:** each renderer's weather effect (its picture with the rain node, less its picture with
  FellowEngine's fluids off), then how far apart the two effects are.

| Compatibility, against Forward+ | before | after |
|---|---:|---:|
| `rain`: against the golden, levels mean | 75.186 | **41.022** |
| `rain`: the effects apart, levels mean | 25.741 | **8.971** |
| `snow_patches`: against the golden, levels mean | 61.161 | **31.939** |
| `snow_patches`: the effects apart, levels mean | 80.843 | **9.690** |

The dry `snow_patches` is itself 26.7 levels apart between the renderers.

* **`rain`.** The street is wet and dark, with puddles that mirror the sky. Under the roof it stays dry, at the roof's
  outline. Still missing: the ripples, and the rainbow, which is Forward+ and Mobile only. Compatibility's brighter
  baseline makes its darkening larger in levels (−34 against −26).
* **`snow_patches`** is new: thin snow (0.35) and hoarfrost (0.6) on dark stone, under a dimmed sun, with a roof.
  The bare patches are in the same places and shapes as on Forward+, so the computed noise is the texture's. Under the
  roof it stays bare. The box's sides are frosted, as on Forward+. Compatibility's snow is whiter: it saturates where
  Forward+'s is
  light grey-blue, its brighter lighting again.
* **`snow`** (white ground) cannot show it. The dry ground is already 255 on Compatibility: 8.948 → 8.972 levels.
* **16 texture units** (decision 0547's `compatibility_units`) draw `rain` and `snow_patches` as with the driver's
  units, pixel for pixel.
* **The whole suite:** 111 scenes (`base/snow_patches`, `compatibility/rain`, `compatibility/snow_patches` and the same
  two in `compatibility_units` new), 110 identical, `base/gi_cover` 1 level off in 1.05 % of its pixels, within its
  known tolerance; Forward+ and Mobile exact after the include's macros; 27 minutes.

**The cost is not measured** (no GPU). The noise costs four hashes per lookup (up to 11 lookups in thin snow), where
Forward+ makes one texture read. The specialization compiles each lit material once more when the first rain node
appears.

## Decision

KEEP. Rain, puddles, frost and snow now show on the web's renderer.

Not done:
* **The ripples** would take a fragment pass in place of the kernel, and a half-float render target (WebGL 2 needs
  `EXT_color_buffer_float`).
* **The tracks:** the same, for their kernel.
* **The weathering:** its layers are heightfields rendered with a RenderingDevice.

Rejected:
* **The noise texture made on the CPU and uploaded once.** It would be exact at every mip level, but it costs a
  sampler in every wet material. The computed noise matches it where its patterns are seen.

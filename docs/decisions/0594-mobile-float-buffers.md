# 0594 — the Mobile renderer's 3D buffers and sky textures in half floats

Status: **KEEP** (`post/mobile_float_buffers`, off, start-up) · Branch `fellow/geometry` · Code:
* `servers/rendering/renderer_rd/storage_rd/render_scene_buffers_rd.cpp`: the buffers' format and luminance multiplier;
* `servers/rendering/renderer_rd/forward_mobile/render_forward_mobile.cpp`: the sky's texture format and multiplier, the
  pipelines compiled ahead for the format, the default specialization, the canvas background's copy, the shader define;
* `servers/rendering/renderer_rd/shaders/forward_mobile/scene_forward_mobile{,_inc}.glsl`: the sky's radiance read at
  its own scale (`FELLOW_MOBILE_FLOAT_SKY`);
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `mobile_float_buffers` group.

## Problem

After milestone 435, Mobile's mean distance from Forward+ outside the GI scenes was 1.16 levels, twice Compatibility's.
No single scene made it. The difference images showed two faults in almost every scene:
* **Clipped light.** `glow_levels` (3.12 levels) had no halo around its emissive sun. `background_color` lost the glow
  of its light bulb.
* **Bands.** `shadowed_street` (2.35), `light_function` (2.16) and `pos_cache` (2.18) showed rings over their dark
  floors, and the floors were darker on average.

Both come from the format of Mobile's 3D buffer. Mobile draws the scene into a 10-bit unorm buffer
(`A2B10G10R10_UNORM_PACK32`) holding the light times 0.5 (its luminance multiplier is 2):
* light above 2.0 before tone mapping clips, which also takes it from the glow;
* the darks are quantized in linear steps of 2/1023, about 0.002, which band after tone mapping and sRGB encoding.

The sky's textures are 10-bit too, at the same half scale. The scene shader multiplies the sky's radiance by
`REFLECTION_MULTIPLIER` (2.0) to undo it.

Forward+ draws into `R16G16B16A16_SFLOAT` at scale 1. Mobile does the same when the render target uses HDR
(`viewport/hdr_2d`), but that also turns the 2D canvas, the tone mapper's output and the blit to the screen linear: 36
to 49 levels off on every scene.

## Change

`rendering/fellow/post/mobile_float_buffers` (off, read at start-up). With it:
* **The scene buffers.** Mobile's render buffers are made in half floats, with luminance multiplier 1, as with an HDR
  render target, while the target stays as it is. Its 2D, the tone mapper's sRGB output and the debanding stay stock's.
  The tone mapper sees the buffers' format, so AgX's white is no longer limited to 2.0, as on Forward+.
* **The sky.** The sky's radiance and its half- and quarter-resolution textures are half floats too, written at scale 1.
  Its baked exposure follows, and the scene shader reads its radiance without `REFLECTION_MULTIPLIER`
  (`FELLOW_MOBILE_FLOAT_SKY`). Reflection probes keep their 10-bit atlas and the multiplier. (Decision 0598, milestone
  440, put the probes in half floats too and read them without the 2: the define is now
  `FELLOW_MOBILE_FLOAT_REFLECTIONS`, and `REFLECTION_MULTIPLIER` is 1 with it.)

  Without this the sky's half-resolution textures, written at half scale, would be read back at scale 1. The aerial
  perspective and the volumetric fog read the radiance directly, and now get it at the scale Forward+ gives them.
* **Pipelines and copies.** The pipelines compiled ahead are for the float format, with luminance multiplier 1 as the
  default specialization. The canvas background's copy into the scene uses the buffers' own multiplier in place of a
  fixed 2.0.

Off, the frame is stock's: only constants that equal stock's values were added.

## Measurements

Every base scene on Mobile (lavapipe, full precision, its volumetric fog and light clusters on) against Forward+'s
goldens, levels mean (pixels more than 16 levels off):

| scene | before | with this option |
|---|---:|---:|
| `glow_levels` | 3.120 (8 460) | **0.607** (4) |
| `shadowed_street` | 2.349 (0) | **0.050** (0) |
| `pos_cache` | 2.184 (0) | **0.019** (0) |
| `light_function` | 2.158 (0) | **0.034** (0) |
| `blades` | 2.066 (284) | **1.177** (280) |
| `soft_lights` | 1.921 (20) | **0.642** (18) |
| `background_color` | 1.487 (223) | **1.089** (66) |
| `meadow` | 1.351 (0) | **0.225** (0) |
| `terrain` | 1.343 (0) | **0.705** (0) |
| `sun_shafts` | 1.116 (0) | **0.118** (0) |
| `lights` | 1.038 (144) | **0.318** (145) |
| `water` | 1.007 (118) | **0.724** (199) |
| `glossy_horizon` | 3.355 (9 856) | **2.974** (10 383) |

* **59 of the 61 scenes are closer.** `gi_cover`, one of the GI scenes that Mobile does not draw, is 0.03 further;
  `rain` is unchanged (1.146 → 1.142).
* **Mobile's mean without the GI scenes** goes from 1.155 to **0.575**, the same as Compatibility's (0.56). 50 of the 61
  scenes are within 1 level (35 before) and 54 within 2 (48).
* **The quantization was everywhere.** Lit dark surfaces lost up to a level in every scene. Scenes such as `face`,
  `hair`, `ies_lights` and `sky_gradient` go from 0.7–1.0 to 0.03–0.06 levels.
* **The sky's textures.** With the scene buffers alone, the six scenes measured first came out within 0.004 levels of
  these. The sky's textures barely move the pictures; they keep its half-resolution textures and its fog at the right
  scale.

What is left of the larger gaps:
* `screen_light` (5.28): AreaLight3D's texture is blurred less on Mobile.
* `glossy_horizon` (2.97) and `ripples` (2.00): the sky's reflection near the horizon. Mobile filters the radiance in
  raster passes.
* `blades` (1.18): the blades' coverage.

No GPU here, so the cost is counted, not measured. The colour buffer doubles in size, from 4 to 8 bytes a pixel, and so
does its bandwidth, which a tile-based phone GPU feels most when it resolves or stores the tile. The sky's radiance
doubles in size as well.

The suite: 303 of 305 scenes (7 new: the `mobile_float_buffers` group) identical to their goldens; `gi_cover` 1 level
off in 0.08 % of its pixels in `base` and 0.10 % in `sdfgi_gather` (SDFGI's known variation); every other picture
unchanged, the Mobile groups included; the release template's pictures identical to the editor build's; no errors; 97
minutes.

## Decision

KEEP, off by default: the buffers' memory and bandwidth double, which a phone pays every frame, and the stock trade
(precision for bandwidth) is Godot's for Mobile. With the option, Mobile's picture is within half a level of Forward+'s
on most scenes, where stock's 10-bit buffer clipped and banded it.

## Rejected

* **`rendering/viewport/hdr_2d`.** It gives the 3D buffers the same format, but also makes the render target and the 2D
  linear: 36 to 49 levels off.
* **Only the scene buffers.** The sky's half-resolution textures would have been read at the wrong scale.

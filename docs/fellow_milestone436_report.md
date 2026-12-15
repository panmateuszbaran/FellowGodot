# FellowEngine — milestone 436 report (Mobile's light in half floats)

Status: **FINAL** (2026-12-15). Branch `fellow/geometry`. Decision 0594. The cloud container; no GPU.

## What

After milestone 435, Mobile's mean distance from Forward+ outside the GI scenes was 1.16 levels, twice Compatibility's,
spread over every scene. The difference images showed two faults:
* **Clipped light.** `glow_levels` had no halo around its emissive sun.
* **Bands.** Dark floors showed rings: `shadowed_street`, `light_function`, `pos_cache`.

Both come from Mobile's 3D buffer: 10 bits a channel, holding the light times 0.5. Light above 2.0 clips, and the darks
are quantized in steps of about 0.002. The sky's textures are 10-bit at the same half scale. Forward+ uses half floats.

**The change (decision 0594):** `rendering/fellow/post/mobile_float_buffers`, off by default.
* Mobile's 3D buffers are half floats at scale 1. The render target, the 2D and the tone mapper's sRGB output stay as
  they are, unlike with `hdr_2d`, which turns them linear.
* The sky's radiance and half- and quarter-resolution textures are half floats too, read at their own scale. Reflection
  probes keep theirs.
* The pipelines compiled ahead follow the format.

## Measurements

Mobile with its volumetric fog and light clusters on, levels from Forward+:

| scene | before | **after** |
|---|---:|---:|
| `glow_levels` | 3.12 | **0.61** |
| `shadowed_street` | 2.35 | **0.05** |
| `pos_cache` | 2.18 | **0.02** |
| `light_function` | 2.16 | **0.03** |
| `soft_lights` | 1.92 | **0.64** |
| `meadow` | 1.35 | **0.23** |
| `terrain` | 1.34 | **0.71** |

* 59 of the 61 base scenes are closer. `gi_cover`, a GI scene, is 0.03 further and `rain` is unchanged.
* Mobile's mean without the GI scenes went from 1.16 to **0.58**, level with Compatibility's 0.56.
* 50 scenes are within 1 level (35 before) and 54 within 2 (48 before).

**Cost:** not measured, no GPU. The colour buffer and its bandwidth double, from 4 to 8 bytes a pixel, and so does the
sky's radiance. A tile-based phone GPU pays for this on every resolve and store.

**The suite:** 303 of 305 scenes (7 new: the `mobile_float_buffers` group) identical to their goldens; `gi_cover` 1
level off in 0.08 % of its pixels in `base` and 0.10 % in `sdfgi_gather` (SDFGI's known variation); every other picture
unchanged, the Mobile groups included; the release template's pictures identical to the editor build's; no errors; 97
minutes.

## Next

Mobile's remaining gaps, levels from Forward+:
* `screen_light` (5.3): AreaLight3D's texture. Mobile blurs the mip levels of its atlas with a 13-tap raster
  downsample about a third as wide as Forward+'s compute blur. Milestone 437 has the fix written.
* `glossy_horizon` (3.0), `ripples` (2.0): the sky's reflection near the horizon, from Mobile's raster radiance filter.
* `blades` (1.2), `background_color` (1.1).

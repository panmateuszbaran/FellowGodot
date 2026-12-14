# 0583 — the exact sRGB curves on the Compatibility renderer

Status: **KEEP** (`shading/compatibility_exact_srgb`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/shaders/tonemap_inc.glsl`, `effects/{copy,cubemap_filter,fellow_volumetric_fog,fellow_hdr_screen}.glsl`:
  the curves;
* `drivers/gles3/rasterizer_scene_gles3.cpp`, `effects/{copy_effects,cubemap_filter,post_effects,fellow_light_accum,fellow_hdr_screen}.cpp`:
  the define;
* `servers/rendering/shader_preprocessor.cpp`: `FELLOW_COMPATIBILITY_EXACT_SRGB` for user shaders;
* `modules/fellow_fluid/fellow_water_shader.h`, `scene/resources/material.cpp`,
  `modules/visual_shader/vs_nodes/visual_shader_nodes.cpp`: their inverses and VisualShader's nodes;
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_exact_srgb` and `compatibility_exact_srgb_hdr_screen` groups.

## Problem

The Compatibility renderer converts between linear light and sRGB in its shaders, with fast approximations
(`tonemap_inc.glsl`, from chilliant.blogspot.com, 2012):
* **The encoding**, `max(1.055 x^(1/2.4) - 0.055, 0)`, has no linear segment. It turns linear values below 0.0008 black
  (about 3 levels of 255) and darkens those up to about 10 levels. At linear 0.0012 it gives 2.3 levels for 4.
* **The decoding**, a cubic, gives 0.000194 at 0.01 where the curve gives 0.000774: a quarter of the light.

Forward+ and Mobile encode exactly, and the GPU's sRGB formats decode exactly. Every near-black surface and background on
Compatibility came out darker than on Forward+. Milestone 424 drew background colours through the shaders, which made
it visible: with every Compatibility option, `light_function` went from 1.12 to 1.58 levels from Forward+ and
`shadowed_street` from 0.81 to 1.06.

## Change

`rendering/fellow/shading/compatibility_exact_srgb` (off, read at start-up). The shaders define `FELLOW_EXACT_SRGB`, and
`linear_to_srgb()` and `srgb_to_linear()` use the exact curves: the linear segment below 0.0031308 (0.04045 in sRGB),
the 2.4 power above. The define reaches:
* the scene and sky shaders;
* the post-processing, copy and radiance filtering shaders;
* FellowEngine's light resolve, HDR screen and volumetric fog passes. The HDR screen pass's inverse of the encoding
  (decision 0578) becomes the exact decoding.

Code written for Compatibility that undoes the renderer's curves uses their exact inverses with the option:
* FellowWater3D's output and screen reads, through `FELLOW_COMPATIBILITY_EXACT_SRGB`, which the shader preprocessor
  defines on Compatibility for every user shader;
* StandardMaterial3D's refraction in linear light (decision 0578), whose code is generated, not preprocessed;
* VisualShader's sRGB conversion nodes, which copied the renderer's approximations on low-end renderers.

## Measurements

The base scenes, every Compatibility option (decisions 0581 and 0582 included), against Forward+'s goldens (lavapipe):

| scene | without | **with** |
|---|---:|---:|
| `light_function` | 1.58 | **0.59** |
| `shadowed_street` | 1.06 | **0.77** |
| `ies_fog` | 0.88 | **0.65** |
| `sun_shafts` | 0.38 | **0.22** |
| `ies_lights` | 0.57 | **0.41** |
| `lightning` | 0.20 | **0.07** |
| `many_lights` | 0.22 | **0.12** |
| average | 2.47 | **2.43** |
| average without the 4 GI scenes | 0.91 | **0.87** |

* 10 scenes come closer and none goes further; 36 are within 1 level (34 before). No errors.
* Against milestone 423, before the background colour, the four scenes milestone 424 took further are now:
  * `light_function` 1.12 → 0.59;
  * `shadowed_street` 0.81 → 0.77;
  * `many_lights` 0.16 → 0.12;
  * `ies_lights` 0.34 → 0.41.

On stock Compatibility, with no other option, 17 scenes average 26 levels from Forward+:
* 11 come closer, the most `shadowed_street` (4.52 → 3.72);
* 4 go further, by 0.46 at most (`terrain`, `terrain_holes`, `interiors`, `meadow`).

Where materials are not linear (decision 0578's options without decision 0579's), the refraction uses the exact
inverses:
* `water` 0.44 → 0.44;
* `refraction` 0.26 → 0.30;
* `ripples` 0.20 → 0.20.

The ground of `refraction` moves by 1 level in rounding (its default material's albedo decoded by the curve in place of
the cubic).

No GPU here, so the cost is counted, not measured. Each conversion takes a power, a multiplication and a select where
stock takes a power or a cubic: one encoding per pixel and pass, and the decodings of colours and radiance.

The suite: 258 of 260 scenes (10 new: the `compatibility_exact_srgb` and `compatibility_exact_srgb_hdr_screen` groups)
identical to their goldens; `gi_cover` 1 level off in 0.08 % of its pixels and its `sdfgi_gather` picture in 0.11 %
(SDFGI's known variation; the release template's 1 level from the editor build's in 0.02 %); every other picture
unchanged; the release template's other pictures identical to the editor build's; no errors; 86 minutes.

## Correction (milestone 426)

The measurements above were taken with stale shader headers (decision 0584).
* The effect shaders include the parent folder's `tonemap_inc.glsl`, but their headers did not depend on it.
* `post.glsl` and `fellow_light_resolve.glsl` kept the approximate curves with the option on: the post-processing
  pass's decoding, and the encoding of the light sum (decision 0552).

Built correctly, with every other option, against Forward+'s goldens:

| scene | without | measured | **correct** |
|---|---:|---:|---:|
| `shadowed_street` | 1.06 | 0.77 | **0.18** |
| `ies_lights` | 0.57 | 0.41 | **0.26** |
| `many_lights` | 0.22 | 0.12 | **0.09** |
| `materials` | 1.25 | 1.25 | **1.52** |
| average without the 4 GI scenes | 0.91 | 0.87 | **0.86** |

* 11 base scenes come closer and 1 goes further.
* `materials` is post-processed (glow, SSAO), and its picture went through the cubic decoding. That decoding
  overestimates values above 1 (its HDR range) by up to 4 %, which had hidden a part of its missing glow. Decision 0584's glow takes it
  to 1.22.
* The other scenes are as measured.

Four goldens of `compatibility_exact_srgb` are blessed again: `shadowed_street`, `ies_lights`, `many_lights` and
`background_color`. Measured again on stock Compatibility alone, the figures stand: 11 of 17 scenes closer, 4 further
by 0.46 at most.

## Decision

KEEP, off as the other Compatibility options.

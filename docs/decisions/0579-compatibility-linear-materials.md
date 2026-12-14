# 0579 — Compatibility's scene materials in linear light

Status: **KEEP** (`shading/compatibility_linear_materials`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/storage/material_storage.cpp`: colours linearized at upload, colour textures decoded where sampled;
* `drivers/gles3/shaders/scene.glsl`: `fellow_srgb_texel()`, `ALBEDO` and `EMISSION` taken as linear;
* `drivers/gles3/rasterizer_scene_gles3.cpp`: the define, the default material's albedo;
* `drivers/gles3/effects/fellow_hdr_screen.cpp`, `.../fellow_hdr_screen.glsl`: the screen left linear;
* `servers/rendering/shader_preprocessor.cpp`: `FELLOW_COMPATIBILITY_HDR_SCREEN` and
  `FELLOW_COMPATIBILITY_LINEAR_MATERIALS` for shaders;
* `scene/resources/material.cpp`: sRGB vertex colours; decision 0578's refraction branch not with the option;
* `modules/fellow_fluid/fellow_shared_shaders.h`, `fellow_water_shader.h`, `modules/fellow_world/fellow_terrain_3d.cpp`:
  FellowEngine's own conversions left out;
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_linear_materials` group.

## Problem

The Compatibility renderer runs a material's code on sRGB values:
* its colour uniforms are uploaded as they are;
* its colour textures are sampled as stored;
* after the code, `ALBEDO` and `EMISSION` are decoded with a cubic.

Forward+ and Mobile run the same code on linear values: colours are linearized at upload and textures are read
through sRGB views. A material that only multiplies a colour by a texture comes out nearly the same either way.
Anything else differs:
* a mix of two colours;
* a scale of one;
* a sum of layers;
* alpha weighting in hair cards.

FellowEngine's shaders (the water, the terrain, the interiors) convert colours themselves on Compatibility: they decode
what comes in and encode what goes out. Milestone 417 gave the sky's shaders linear light; the scene's materials kept
stock's way.

## Change

`rendering/fellow/shading/compatibility_linear_materials` (off, read at start-up). With it on:
* **Colours.** A scene material's `source_color` uniforms (their defaults too), and every Color it is given, are
  linearized when uploaded, as on the other renderers (milestone 417's code, for the scene's materials).
* **Textures.** Every sampling call on a `source_color` texture is wrapped in an exact sRGB decode when the shader is
  compiled. So is every call of the shader's own function that takes such a texture first and returns a vec4.
  StandardMaterial3D's triplanar mapping samples through such a function. Without this, `terrain_albedo`'s triplanar
  plane came out 7.8 levels off.
* **Outputs.** The scene shader no longer decodes `ALBEDO` and `EMISSION`.
* **The default material** (a mesh without one) is 0.6 in linear light, without decision 0555's encoding.
* **sRGB vertex colours.** StandardMaterial3D decodes them as on the other renderers. `OUTPUT_IS_SRGB` stays true,
  because the material code also uses it for the depth's range.
* **FellowEngine's shaders.** The shader preprocessor defines `FELLOW_COMPATIBILITY_LINEAR_MATERIALS` (and, for
  decision 0578, `FELLOW_COMPATIBILITY_HDR_SCREEN`) on Compatibility when the option is on. FellowEngine's colour
  macros, the terrain's texel functions and the water's output encoding then leave colours as they are.
* **The screen texture.** With `compatibility_hdr_screen` it holds linear light, as on the other renderers. The water
  stops decoding it, and StandardMaterial3D's refraction uses stock's code.

Not converted:
* a colour texture sampled in a function of the shader's own that returns something else;
* global and instance uniforms' colours;
* the screen texture without `compatibility_hdr_screen`, which stays tone-mapped sRGB. A material that reads it then
  takes sRGB as linear.

Texture filtering still averages the stored sRGB values, then decodes. The other renderers' sRGB views decode, then
average.

## Measurements

Compatibility with every option, the screen before tone mapping included, against Forward+'s goldens (lavapipe), 58
base scenes: 19 move closer to Forward+, 22 further, 17 do not move.

| scene | without | **with** |
|---|---:|---:|
| `hair` (cards) | 3.49 | **2.33** |
| `hair_strands` (cards on Compatibility) | 3.92 | **2.81** |
| `terrain` / `terrain_holes` | 1.39 | **1.09** |
| `terrain_vt` | 1.83 | **1.55** |
| `interiors` | 1.16 | **0.92** |
| `screen_light` | 2.27 (1 658 px over 16) | **2.02** (33) |
| `terrain_albedo` | 1.28 | **1.13** |
| `decals` | 0.87 | **0.74** |
| `materials` | 0.98 | 1.26 |
| `rain` | 1.13 | 1.26 |
| `crowd`, `cloth`, `cape`, `structure`, `destruction` | 0.39-0.57 | 0.46-0.64 |

The average goes from 2.78 to 2.73 levels (1.24 to 1.19 without the four GI scenes).

Of the scenes further away:
* **`materials`:** its emissive ball. Stock's cubic decode of its emission `(0.8, 4, 2.4)` gave `(0.6, 30, 8)`, seven
  times Forward+'s green. Compatibility's glow, computed after the draws from an sRGB picture, spreads less than
  Forward+'s, and the overshoot made up for it.
* **The character scenes** move by 0.07-0.08 levels: many of their pixels get 1 level darker, 0.2 levels on average.
  Stock's cubic decodes a mid-grey about 0.4 % brighter than the exact curve, and that offset something else that is
  darker than Forward+.
* **`rain`** gets darker in 4 % of its pixels.

`water` stays at 0.44 levels (its conversions left out, the screen linear) and `refraction` goes from 0.26 to 0.30.

No GPU here: the cost is an sRGB decode per colour texture sample, in place of a cubic per fragment.

The suite: 232 of 233 scenes (10 new: the `compatibility_linear_materials` group) identical to their goldens and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture, Forward+'s, Mobile's and
Compatibility's without the option, unchanged; the release template's pictures identical to the editor build's; no
errors; 81 minutes.

## Decision

KEEP, off as the other Compatibility options. It gives Compatibility the other renderers' meaning of a material's
colours. Most of the gain is where materials mix colours, and most of the loss is where stock's errors offset others.
Recommended with `compatibility_hdr_screen`.

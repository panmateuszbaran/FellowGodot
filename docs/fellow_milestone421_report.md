# FellowEngine — milestone 421 report (Compatibility's scene materials in linear light)

Status: **FINAL** (2026-12-14). Branch `fellow/geometry`. Decision 0579. The cloud container; no GPU.

## What

The Compatibility renderer runs a material's code on sRGB values and decodes `ALBEDO` and `EMISSION` after it. So
mixing, scaling and summing colours in a material happen in sRGB, where Forward+ and Mobile work in linear light.
Milestone 417 changed this for the sky's shaders. This milestone does the same for the scene's materials.

**The change (decision 0579).** `rendering/fellow/shading/compatibility_linear_materials` (off, start-up):
* colour uniforms (and every Color a material sets) are linearized when uploaded;
* `source_color` textures are decoded where sampled: every sampling call on one, and every call of the shader's own
  function that takes one first and returns a vec4. StandardMaterial3D's triplanar mapping goes through such a function;
  missing it put `terrain_albedo`'s plane 7.8 levels off in the first measurement;
* `ALBEDO` and `EMISSION` are taken as linear;
* the default material's albedo is linear, and StandardMaterial3D's sRGB vertex colours are decoded as on the other
  renderers.

FellowEngine's own shaders convert colours on Compatibility. The shader preprocessor now defines
`FELLOW_COMPATIBILITY_LINEAR_MATERIALS` and `FELLOW_COMPATIBILITY_HDR_SCREEN` there when the options are on, and those
conversions step aside. With milestone 420's screen before tone mapping, the screen texture holds linear light, as on
the other renderers.

## Measurements

Compatibility with every option against Forward+ (lavapipe), 58 base scenes: 19 closer, 22 further, 17 unchanged.
The average goes from 2.78 to 2.73 levels (1.24 to 1.19 without GI).

| scene | without | **with** |
|---|---:|---:|
| `hair` | 3.49 | **2.33** |
| `hair_strands` | 3.92 | **2.81** |
| `terrain` | 1.39 | **1.09** |
| `interiors` | 1.16 | **0.92** |
| `screen_light` | 2.27 | **2.02** |
| `decals` | 0.87 | **0.74** |
| `materials` | 0.98 | 1.26 |
| `rain` | 1.13 | 1.26 |

The scenes that move away do so because stock's errors offset others:
* `materials`: the emissive ball's overshooting emission made up for Compatibility's narrower glow;
* the character scenes, by 0.07-0.08 levels: stock's cubic decodes mid-greys slightly brighter than the exact curve.

**Cost:** an exact sRGB decode per colour texture sample, in place of a cubic per fragment. Not measured, no GPU.

**The suite:** 232 of 233 scenes (10 new: the `compatibility_linear_materials` group) identical to their goldens and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture, Forward+'s, Mobile's and
Compatibility's without the option, unchanged; the release template's pictures identical to the editor build's; no
errors; 81 minutes.

## Next

* **GI on Compatibility**, the widest gap left (17-37 levels).
* Texture filtering in linear light (sRGB texture formats) for Compatibility's colour textures.
* Global and instance uniforms' colours under the option.

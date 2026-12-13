# 0574 — the Compatibility renderer's sky shaders in linear light

Status: **KEEP** (`shading/compatibility_linear_sky`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/storage/material_storage.{h,cpp}`: a sky material's colours linearized when uploaded; its
  `source_color` textures' sampling calls wrapped in a decode;
* `drivers/gles3/shaders/sky.glsl`: the decode, and `COLOR` taken as linear (`FELLOW_LINEAR_SKY`);
* `drivers/gles3/rasterizer_scene_gles3.cpp`: the define;
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_linear_sky` group, `sky_gradient` and `sky_panorama`.

## Problem

The gap analysis after milestone 416 left 28 of the suite's 50 base scenes between 2 and 6 levels from Forward+ on
Compatibility, every option on, most of them 2.4-3.6: scenes with nothing in common but ProceduralSkyMaterial. The
differences sat in their skies, worst just under the horizon, where Compatibility's ground was browner and darker
(125, 120, 115 against 147, 147, 148 in `crowd`). Forward+ and Mobile agree with each other there. The sky alone, the
default ProceduralSkyMaterial at the horizon: 3.9 levels from Forward+.

The renderers run a sky shader's code in different spaces:
* **Forward+ and Mobile** upload a material's colours in linear light (a Color, and a `source_color` uniform's
  default), read its `source_color` textures through sRGB views, which return linear values, and take `COLOR` as linear.
* **Compatibility** uploads the colours as they are (sRGB), samples the textures as stored and linearizes `COLOR` after
  the code, after multiplying it by the sky's energy.

So the sky's arithmetic happens on sRGB values. ProceduralSkyMaterial mixes its ground colour from the horizon's grey to
the ground's brown along a curve; mixed in sRGB and then decoded, the mixture is darker than one mixed in linear light.
A panorama shown at 1.5 times its energy came out washed out: 1.5 times its sRGB values, decoded. The radiance cubemap
is drawn by the same shader, so the sky's light on surfaces differed too.

## Change

`rendering/fellow/shading/compatibility_linear_sky` (off, start-up). With it, the Forward+ semantics on Compatibility:
* **Colours.** A sky material's vec3 and vec4 uniforms are linearized in the uniform buffer, as the RenderingDevice
  renderers fill theirs: a Color (or a PackedColorArray) a material sets, unless the uniform disables colour conversion,
  and a `source_color` uniform's default.
* **Textures.** When the sky shader is compiled, every sampling call (`texture`, `textureLod`, `textureGrad`,
  `textureProj`, `textureProjLod`, `texelFetch`) whose sampler is a `source_color` texture uniform is wrapped in
  `fellow_srgb_texel()`, which decodes its colour exactly (the piecewise sRGB curve, as hardware sRGB views do).
  The generated code names such a uniform `m_<name>`; the rewrite finds the call's closing parenthesis by counting.
* **The result.** `COLOR` is no longer linearized; the sky's energy multiplies the linear value.

Light colours were already linear in Compatibility's sky shader. A texture passed to a function of the shader's own as a
parameter is sampled under the parameter's name and is not decoded; none of the engine's sky materials does that.

## Measurements

Compatibility with every option (`compatibility_all`'s, the light grid and the spot bias) against Forward+'s golden,
lavapipe:

| scene | stock's sky | **linear** |
|---|---:|---:|
| the default ProceduralSkyMaterial alone | 3.908 | **0.975** |
| `sky_gradient` (new: that sky, a glossy and a rough ball) | 3.696 | **1.106** |
| `sky_panorama` (new: a panorama at 1.5 times its energy) | 26.973 | **0.761** |

Every base scene: of the 50 that milestone 416's gap analysis measured, 33 move closer to Forward+ and none further.

| | without | **with** |
|---|---:|---:|
| mean levels | 4.706 | **3.378** |
| under 2 | 14 | **34** |
| under 4 | 36 | **42** |
| under 8 | 45 | **46** |

The largest moves: `hair` 7.73 → 3.47, `hair_strands` 8.04 → 3.91, `traversal` 3.52 → 0.63, `fire` 4.83 → 2.08, `cloth`
3.24 → 0.50, `crowd` 3.20 → 0.61, `rain` 7.62 → 4.96, `snow_patches` 4.07 → 1.49, `ripples` 1.52 → 0.31, `shadows` 1.39 →
0.48. Over all 54 base scenes: 38 within 2 levels, 3.17 on average.

What is left in the sky is the dithering's noise (6 levels at most in the sky alone). `sky_panorama`'s rough ball is
more saturated than Forward+'s on Compatibility with or without the option: the radiance cubemap's filtering.

No GPU here: the cost is an sRGB decode per texture sample of a sky with textures (none in ProceduralSkyMaterial's
default), and nothing per pixel otherwise.

The suite: 214 of 215 scenes (14 new: `sky_gradient` and `sky_panorama` in `base` and `compatibility_all`, the
`compatibility_linear_sky` group's 10) identical to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels
(SDFGI's known variation); the release template's pictures identical to the editor build's; no errors; 80 minutes.

## Decision

KEEP, off by default as the other Compatibility options.

Rejected: decoding every texture a sky samples. A texture without `source_color` (a noise or a mask) is data; the other
renderers read it as stored.

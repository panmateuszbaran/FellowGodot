# 0554 — the interiors' colours on the Compatibility renderer

Status: **KEEP** · Branch `fellow/geometry` · Code: `modules/fellow_fluid/fellow_shared_shaders.h`
(`FELLOW_COMPATIBILITY_COLOR_GLSL`), `modules/fellow_world/fellow_interior_material_3d.cpp` · Check: the regression
suite (`interiors` in `compatibility`, `compatibility_units` and `compatibility_linear`, new)

## Problem

Decision 0553 found that the Compatibility renderer handles a material's colours its own way:
* it passes `source_color` colours and textures undecoded;
* it takes ALBEDO and EMISSION as sRGB, converting them to linear after the material's code.

FellowEngine's shaders that work their colours out in linear light draw darker there. FellowInteriorMaterial3D
(decision 0330) is one: a room behind each window, lit by `daylight_color` and `lamp_color`, seen through `glass_tint`,
written to EMISSION. Its colour uniforms came in undecoded, and its linear radiance was converted again. On
Compatibility the rooms were dark: `interiors` was 31.0 levels mean from Forward+'s picture, 13.1 with decision 0552's
option.

## Change

* **A shared snippet.** `FELLOW_COMPATIBILITY_COLOR_GLSL` is a string literal for FellowEngine's shading-language
  shaders. It defines `FELLOW_COLOR_IN()` and `FELLOW_COLOR_OUT()`: on Compatibility they decode a colour and encode a
  result, elsewhere they leave it as it is.
* **The interior shader** reads its three colour uniforms through `FELLOW_COLOR_IN()` and writes EMISSION and ALBEDO
  through `FELLOW_COLOR_OUT()`.
* **The preprocessor.** The interior material's shader is a RenderingServer shader made from its code, which
  `shader_set_code()` takes already preprocessed. The code now goes through `ShaderPreprocessor` first, as a Shader
  resource's does, so that `CURRENT_RENDERER` is resolved. Forward+ and Mobile get the old expressions, in parentheses.

## Measurements

`interiors` on Compatibility (llvmpipe) against Forward+'s golden (lavapipe), levels mean (pixels more than 16 off):

| | stock sum | with `lights/compatibility_linear_sum` |
|---|---:|---:|
| before | 31.026 (80 312) | 13.095 (28 884) |
| after | **24.830** (76 143) | **4.520** (5 058) |

* **With the option** the rooms behind the windows look as they do on Forward+. The bedroom's lamp, the curtains, and
  the drapes beside the shop's window match.
* **Without it** the frame is still too bright by stock's sRGB sum (decision 0552), but the rooms are no longer dark.
* **Forward+'s picture is unchanged.**
* **The whole suite:** 136 scenes (`interiors` in three Compatibility groups new), 134 identical, `gi_cover` 1 level off
  in 0.08 % of its pixels in `base` and `sdfgi_gather`, within its known tolerance; Forward+'s and Mobile's `interiors`
  unchanged; 30 minutes.

## Decision

KEEP.

Next, checked against their scenes: FellowEngine's other shading-language shaders with linear colours on
Compatibility, using the same snippet. These are the burning objects' ash and char, the hair, the lightning's bolt,
the rain's drops, and the shallow water's foam. The FFT water does not draw its waves on Compatibility at all (its
spectrum is compute): that is a port of its own.

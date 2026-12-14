# 0578 — Compatibility's screen texture with the light before tone mapping

Status: **KEEP** (`shading/compatibility_hdr_screen`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/effects/fellow_hdr_screen.{h,cpp}`, `drivers/gles3/shaders/effects/fellow_hdr_screen.glsl` (new): the
  conversion pass;
* `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`: the pass after the screen's copy;
* `scene/resources/material.cpp`: StandardMaterial3D's refraction in linear light;
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_hdr_screen` group (`water`, `refraction`, `ripples`), `base/refraction`.

## Problem

After milestone 419 the suite's `water` scene was still 5.9 levels from Forward+ on Compatibility with every option.
All of it came from the water's screen-space reflections: where a ray finds nothing near, the water takes the colour the
screen shows in the ray's direction, the far sky. With a linear tone mapper the scene was 0.35 levels off; with its
own (filmic) 5.9.

The two renderers' screen textures hold different things:
* **Forward+ and Mobile** copy the colour buffer before tone mapping: the scene's light.
* **Compatibility** tone-maps and encodes each draw's colour as it draws it, when the environment's effects (glow, SSAO,
  adjustments, scaling) do not need a pass after the draws. Its copy holds the picture as shown.

FellowWater3D decodes the sRGB but cannot undo the tone mapping, so the reflected sky goes through the tone mapping a
second time, brighter and flatter. A plain unshaded quad that shows the screen texture is invisible on Forward+. On
Compatibility it stands out 7.7 levels with the filmic tone mapper, 9.0 with ACES.

## Change

`rendering/fellow/shading/compatibility_hdr_screen` (off, read at start-up). After stock's copy of the picture, a
full-screen pass writes a half-float texture, and materials read it in its place:
* it decodes the copy with the inverse of the scene shader's sRGB curve;
* it undoes the tone mapping, when the draws applied it: Reinhard, Filmic and ACES analytically (each a quadratic per
  channel, ACES between the inverses of its matrices), AgX's curve by pieces (its toe and its shoulder) between the
  inverses of its matrices, with the environment's white;
* it divides out the exposure;
* it encodes the result again as sRGB. This is the space in which Compatibility takes a material's `ALBEDO` and
  `EMISSION`, so a material that copies the screen into them gets the scene's light, as FellowWater3D's decoding
  expects.

The luminance multiplier (0.25 with glow on a 10-bit target) stays in, because the shader compiler's screen reads divide
it out. When the effects come after the draws, the copy is not tone-mapped and the pass only decodes and divides.

Checked offline against tonemap_inc.glsl's functions: within 1e-12 relative wherever the picture did not clip at white.
What clipped stays at the brightest value each inverse allows.

**StandardMaterial3D's refraction.** It adds the screen's colour, scaled by `1 - alpha`, to `EMISSION`, and scales
`ALBEDO` by `alpha`. Compatibility then decodes both from sRGB, so the scaling happens in sRGB:
* the stock picture is darker by about the power 2.2 of the scale;
* the second tone mapping happened to brighten it back (1.4 levels from Forward+);
* with the screen fixed alone, the scaling's error showed: 4.0 levels.

With the option, the generated shader on Compatibility does the arithmetic in linear light:
* it decodes the refracted colour (and the albedo for its tint);
* it scales and sums in linear light;
* it encodes `EMISSION` and `ALBEDO` again with the inverse of the renderer's cubic.

Forward+'s and Mobile's code is unchanged, as is Compatibility's without the option.

Not with several views (stock's copy is kept).

## Measurements

Compatibility with every option against Forward+'s picture (lavapipe):

| scene | stock's copy | **the light before tone mapping** |
|---|---:|---:|
| `water` | 5.94 (30 036 px over 16) | **0.44** (0) |
| `refraction` (new: StandardMaterial3D's refraction through a glass pane) | 1.37 | **0.26** |
| an unshaded quad showing the screen, filmic | 7.74 | **0.29** |
| the same, ACES / AgX / linear | 9.01 / 0.55 / 0.25 | **0.32 / 0.26 / 0.25** |
| `water` with glow (the effects after the draws) | 1.29 | **1.29** |

`ripples` (no material reads the screen) is unchanged.

No GPU here: the cost is a full-screen pass a frame in which a material reads the screen, and 8 bytes a pixel.

The suite: 221 of 223 scenes (4 new: `refraction` in `base`, the `compatibility_hdr_screen` group's 3) identical to
their goldens and `gi_cover` 1 level off in 0.08 % of its pixels in `base` and 0.7 % in `sdfgi_gather` (SDFGI's known
variation; the release template's there too); the release template's other pictures identical to the editor build's; no
errors; 86 minutes.

## Decision

KEEP, off as the other Compatibility options. Together with milestone 419's table, the water on Compatibility is now
within half a level of Forward+.

# 0585 — a sky's debanding noise in linear light on the Compatibility renderer

Status: **KEEP** (`shading/compatibility_sky_debanding`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/shaders/sky.glsl`: where the noise is added;
* `drivers/gles3/rasterizer_scene_gles3.cpp`: the sky shader's define;
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_sky_debanding` group.

## Problem

ProceduralSkyMaterial and PhysicalSkyMaterial have `use_debanding` on by default. Sky shaders can also ask for it with
`render_mode use_debanding`. The sky shader then adds interleaved gradient noise of ±1/255 per channel (in opposite
signs for green).

Forward+ and Mobile add it where the sky's colour is still linear light, before the tone mapper exposes, tone maps and
encodes it (`renderer_rd/shaders/environment/sky.glsl`). Under a dark sky the tone mapping and the sRGB curve amplify
it: the ground half of `sky_gradient`'s procedural sky (about 50/255) varies by ±4 levels from pixel to pixel. It is
added to the radiance cubemap too.

The Compatibility renderer adds the same noise after its sky shader has tone mapped and encoded the colour. There it
is ±1 level, and with its linear radiance (decision 0562) not in the reflections.

About forty of the suite's base scenes have such a sky. With every Compatibility option the noise's difference alone
put `sky_gradient` 1.1 levels from Forward+: 2 levels in each row of its lower half, with no difference on average.

## Change

`rendering/fellow/shading/compatibility_sky_debanding` (off, read at start-up). The sky shader defines
`FELLOW_SKY_DEBANDING` and adds the noise to the sky's colour before the exposure, as Forward+ adds it before its tone
mapper exposes the buffer. It is added in every pass the sky draws, the radiance cubemap's included. Stock's addition
after the encoding is left out.

The noise is the same function at the same pixels. This renderer draws flipped in y, so its `gl_FragCoord` counts from
the picture's top as Forward+'s does. Each pixel gets Forward+'s noise: `sky_gradient`'s rows read the same values as
Forward+'s golden.

## Measurements

The base scenes, every Compatibility option (decision 0584's glow included), against Forward+'s goldens (lavapipe):

| scene | without | **with** |
|---|---:|---:|
| `sky_gradient` | 1.10 | **0.21** |
| `face` | 1.28 | **0.45** |
| `hair` | 1.18 | **0.66** |
| `hair_strands` | 1.77 | **1.26** |
| `interiors` | 0.91 | **0.43** |
| `snow` | 0.49 | **0.30** |
| average | 2.38 | **2.28** |
| average without the 4 GI scenes | 0.84 | **0.74** |

* 36 scenes come closer and none goes further; 40 are within 1 level (37 before). No errors.
* The scenes without such a sky are unchanged (`lights`, `lightning`, the glow scenes).

No GPU here, so the cost is counted, not measured: the same noise, added in a different place. A sky drawn every frame
pays nothing more, and the radiance passes add it.

The suite: 269 of 270 scenes (6 new: the `compatibility_sky_debanding` group) identical to their goldens and `gi_cover`
1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged; the release template's
pictures identical to the editor build's; no errors; 81 minutes.

## Decision

KEEP, off as the other Compatibility options.

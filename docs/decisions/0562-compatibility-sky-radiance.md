# 0562 — the sky's radiance in linear light on the Compatibility renderer

Status: **KEEP** (`shading/compatibility_sky_radiance`, off, start-up) · Branch `fellow/geometry` · Code:
`drivers/gles3/rasterizer_scene_gles3.{h,cpp}` (the radiance cubemaps and their pass), `drivers/gles3/shaders/sky.glsl`,
`drivers/gles3/shaders/scene.glsl`, `drivers/gles3/effects/cubemap_filter.{h,cpp}`,
`drivers/gles3/shaders/effects/cubemap_filter.glsl`, `servers/rendering/fellow_settings.{h,cpp}` · Check: the regression
suite's `compatibility_sky_radiance` group, `compatibility_all`

## Problem

Milestone 404 found that a plain glossy plane under a procedural sky, without the sun, is 14.4 levels from Forward+ on
the Compatibility renderer with filmic tone mapping. With linear tone mapping it is 3.4.

The cause is in stock's sky radiance on that renderer:
* **The cubemap is tone mapped.** The sky's radiance cubemap is rendered with the sky shader's default specialization,
  which includes `APPLY_TONEMAPPING`. The pass tone maps the sky and encodes it to sRGB, into RGB10_A2.
* **The scene tone maps it again.** The radiance filter decodes, sums and encodes again. The scene shader decodes what
  it reads (the reflections and the sky's ambient light), and then tone maps the draw's light with it, a second time.

Filmic brightens the middle tones (0.5 becomes 0.69), and twice brightens them more (0.84). Every glossy or sky-lit
surface outdoors was too bright on Compatibility, more so the stronger the tone mapper's curve. Forward+ and Mobile keep
the radiance in linear light (half float), before tone mapping.

## Change

`rendering/fellow/shading/compatibility_sky_radiance` (off, read at start-up). It needs float colour targets (on OpenGL
ES, `EXT_color_buffer_float`); without them the renderer keeps stock's radiance. With it on:
* **The cubemaps.** The sky's two radiance cubemaps (raw and filtered) are RGBA16F instead of RGB10_A2.
* **The pass.** The radiance pass binds the sky shader without `APPLY_TONEMAPPING`. The shader leaves its output
  linear in that pass (`FELLOW_LINEAR_RADIANCE` with `USE_CUBEMAP_PASS`), without debanding. The background pass is
  stock's.
* **The filter.** The radiance filter gets a specialization (`FELLOW_LINEAR`) that sums the samples as they are,
  without decoding and encoding. Reflection probes, which use the same filter, keep stock's path.
* **The scene shader.** It reads the radiance as it is (`FELLOW_LINEAR_RADIANCE`): the reflections and the sky's
  ambient light. A sky shader's `RADIANCE` is then linear too, as on the other renderers.

Off, every shader and texture is stock's.

## Measurements

Compatibility on llvmpipe against Forward+'s goldens on lavapipe, levels mean, with every other Compatibility option on
(`compatibility_all`'s settings):

| | without | **with** |
|---|---:|---:|
| the glossy plane of milestone 404 (no sun, filmic) | 14.412 | **4.271** |
| `water` | 11.770 | **6.900** |
| `ripples` | 13.385 | **3.383** |
| `rain` | 15.426 | **8.531** |
| `materials` | 20.567 | **14.265** (the rest: its fog, which Compatibility does not draw) |
| `vehicle` | 9.552 | **3.210** |
| `shadows` | 6.316 | **2.046** |
| the 50 base scenes, mean | 8.380 | **5.866** |
| base scenes within 8 levels | 36 | **41** |
| within 4 levels | 10 | **31** |
| within 2 levels | 8 | 8 |

* **What changed.** 31 of the 50 base scenes come closer. The 17 without a radiance cubemap in their light are the same
  to the pixel. Two come 0.2 levels further: `hair` (7.54 → 7.76) and `hair_strands` (7.87 → 8.06). Their faces were
  already too dark on Compatibility; the sky's ambient light, now dimmer, probably makes them a little darker.
* **What is left.**
  * What Compatibility does not draw: GI (`gi_cover`, `weather_gi`, `sun_gi`, `ies_gi`), fog (`materials`, `sun_shafts`,
    `ies_fog`), rainbows (`rain`).
  * The water's reflections of the screen, tone mapped twice. The screen texture holds the picture as shown.
* **The suite's groups.** `compatibility_sky_radiance` holds `materials`, `shadows`, `water`, `ripples` and `vehicle`,
  with decisions 0552's and 0555's options. `compatibility_all` has the option too: its `materials`, `shadows` and
  `water` were re-blessed (6.7, 6.4 and 5.1 levels from their goldens before).
* **The whole suite:** 167 scenes (`compatibility_sky_radiance`'s 5 new, `compatibility_all`'s `materials`, `shadows`
  and `water` re-blessed), 165 identical; `gi_cover` 1 level off in 0.08 % and 0.10 % of its pixels in `base` and
  `sdfgi_gather` (SDFGI's known variation, in the release template's pictures too); every other release picture
  identical to the editor build's; no errors; 71 minutes in two parts on the container's two cores.
* **Cost.** Not measured: there is no GPU here.
  * The two cubemaps take twice the memory: about 4 MiB more at the default 256 × 256 with its mip levels.
  * The filter's and the scene's reads lose a conversion each.

## Decision

KEEP, off as the other Compatibility options are.

Limits:
* Reflection probes keep stock's path: rendered tone mapped and encoded, then tone mapped again where they are read.
* With no float colour targets the option does nothing.

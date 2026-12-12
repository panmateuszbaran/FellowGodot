# 0563 — reflection probes in linear light on the Compatibility renderer

Status: **KEEP** (`shading/compatibility_linear_probes`, off, start-up) · Branch `fellow/geometry` · Code:
`drivers/gles3/storage/light_storage.{h,cpp}` (the probes' cubemaps and their filtering),
`drivers/gles3/rasterizer_scene_gles3.{h,cpp}` (a probe's pass and its sky), `drivers/gles3/shaders/scene.glsl`,
`drivers/gles3/shaders/sky.glsl`, `servers/rendering/fellow_settings.{h,cpp}` · Check: the regression suite's
`compatibility_linear_probes` group, `compatibility_all`, the new base scene `probe_room`

## Problem

Decision 0562 put the sky's radiance on the Compatibility renderer in linear light. Its reflection probes had the
same fault and one more.

* **Stock's probes.** A probe's faces are rendered as the screen is:
  * tone mapped and encoded to sRGB, into RGB10_A2;
  * each light after the first added by the blending after it is encoded (decision 0552's `sRGB(a) + sRGB(b)`).
* **Then tone mapped again.** The filter decodes, sums and encodes. The scene decodes what it reads from the probe and
  tone maps it a second time.

A probe's reflections and ambient light came out too bright: more so with several lights, and with filmic, ACES or AgX.
Forward+ and Mobile render probes in linear light, half float, before tone mapping.

## Change

`rendering/fellow/shading/compatibility_linear_probes` (off, read at start-up). It needs float colour targets (on
OpenGL ES, `EXT_color_buffer_float`); without them the probes stay stock's. With it on:
* **The cubemaps.** The probes' atlas cubemaps (raw and filtered) are RGBA16F instead of RGB10_A2.
* **A probe's pass.** The scene shader gets a specialization, `FELLOW_LINEAR_OUTPUT`, without `APPLY_TONEMAPPING`. It
  writes its light as it is, in the base pass and the additive passes, so the blending adds the lights in linear light.
  The sky drawn into the probe gets the sky shader's `FELLOW_LINEAR_OUTPUT`.
* **The filter.** Decision 0562's linear specialization filters the probes too.
* **Reading.** The scene shader reads the probes as they are (`FELLOW_LINEAR_PROBES`), for reflections and ambient
  light.

Everything else is stock's: the screen's passes, and every shader and texture when the option is off.

## Measurements

Compatibility on llvmpipe against Forward+'s goldens on lavapipe, levels mean (pixels more than 16 levels off; the
largest difference), with decisions 0552's, 0555's and 0562's options on:

| scene | without | **with** |
|---|---:|---:|
| `lights` (a chrome ball in a probe, three lights, linear tone mapping) | 4.646 (24 343; 254) | **2.061** (5 800; 177) |
| `probe_room` (new: a probe in an open room under the sky, filmic, sun and two lights) | 7.168 (37 973; 114) | 7.194 (38 054; 118) |

* **`lights`.** The chrome ball was black in the probe. It now reflects the lit floor, greyer than on Forward+.
* **`probe_room` is not better, and the code is not why.** The probe's ambient light makes Compatibility's room darker,
  on stock's path and on this one alike:
  * without the probe, Compatibility is 2.216 levels from Forward+;
  * the probe changes Forward+'s picture by 0.297 levels and Compatibility's by 5.241;
  * with the probe's ambient off (`ambient_mode` disabled), Compatibility is 2.236 levels off, as without the probe.

  The probe's reflections are right, and its ambient light (the probe at its roughest level) is too dark there. Stock's
  double tone mapping brightened it a little and hid part of that. The cause is the next milestone's question. Two
  differences found so far:
  * Compatibility mixes the probe's ambient light with the sky contribution and the ambient energy; Forward+ takes the
    probe's light, times its exposure normalization.
  * A rough metal floor is darker on Compatibility under the sky alone too. That points at the roughest reflections in
    general.
* **The suite's groups.**
  * `compatibility_linear_probes` holds `lights` and `probe_room`, with decisions 0552's, 0555's and 0562's options.
  * `compatibility_all` has the option too: its `lights` was re-blessed (2.7 levels from its golden before).
  * `probe_room` is a base scene now: a Forward+ golden.
* **The whole suite:** 170 scenes (`probe_room` new in `base`, `compatibility_linear_probes`' 2 new,
  `compatibility_all`'s `lights` re-blessed), 169 identical; `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's
  known variation); the release template's pictures identical to the editor build's; no errors; 61 minutes in two parts
  on the container's two cores.
* **Cost.** Not measured: there is no GPU here. The probes' cubemaps take twice the memory: 8 bytes a texel instead of
  4.

## Decision

KEEP, off as the other Compatibility options are. It removes a known fault, and `lights` comes to 2.1 levels from
Forward+.

Limits:
* The darker ambient light of probes on Compatibility, above, is not this decision's; it stays.
* The screen's own passes keep stock's encoding: the screen texture holds the picture as shown.

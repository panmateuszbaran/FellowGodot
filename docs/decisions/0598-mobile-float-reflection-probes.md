# 0598 — the Mobile renderer's reflection probes in half floats, read at the scale they are drawn at

Status: **KEEP** (`post/mobile_float_buffers`, off, start-up: now the reflection probes too) · Branch
`fellow/geometry` · Code:
* `servers/rendering/renderer_rd/storage_rd/light_storage.cpp`: the reflection atlas's format, and the format of its
  filtered levels, in half floats with the option;
* `servers/rendering/renderer_rd/shaders/forward_mobile/scene_forward_mobile_inc.glsl`: `REFLECTION_MULTIPLIER` 1 with
  the option (`FELLOW_MOBILE_FLOAT_REFLECTIONS`, which replaces decision 0594's `FELLOW_MOBILE_FLOAT_SKY` and its
  separate sky multiplier);
* `servers/rendering/renderer_rd/forward_mobile/render_forward_mobile.cpp`: the define.

Check: the regression suite's Mobile groups (`probe_room` and `lights` re-blessed where they have the option).

## Problem

After milestone 439, `probe_room` was 0.31 levels from Forward+. Its metal ball and box were about 27 levels too
bright where they reflect the room. Milestone 439's cluster order did not change it.

Mobile draws a reflection probe's faces without render buffers, so at luminance multiplier 1: the light at its own
scale. It stores them in its 10-bit atlas (`A2B10G10R10`), which clips at 1.0. Its scene shader reads the atlas times
`REFLECTION_MULTIPLIER`, 2.0, meant for textures holding half the light like its sky's. So a probe's reflection comes
back twice as bright, except where the 10-bit atlas clipped it.

Decision 0594 put the 3D buffers and the sky in half floats and read the sky without the 2. It left the probes as they
were.

## Change

With `rendering/fellow/post/mobile_float_buffers` on:
* **The atlas.** The reflection atlas and its filtered levels are half floats, as on Forward+, so a probe keeps light
  above 1.0.
* **The multiplier.** The scene shader reads probes and the sky without the 2 (`REFLECTION_MULTIPLIER` 1). Both are
  now stored at the scale they are drawn at.

Off, the atlas's format and the shader are stock's.

Moving the half-float atlas alone did not help: `probe_room` went from 0.310 to 0.341 levels. Without the 10-bit clip,
the doubled reflections were brighter still. The doubling was the cause; the clip had been hiding part of it.

## Measurements

Every base scene on Mobile (lavapipe, full precision, its volumetric fog, light clusters, float buffers, gaussian mips
and DFG on) against Forward+'s goldens, levels mean (pixels more than 16 levels off):

| scene | before | with this change |
|---|---:|---:|
| `probe_room` | 0.310 (1 424) | **0.000** (0) |
| `lights` | 0.080 (156) | **0.001** (0) |

* **The other 59 base scenes measure exactly as before**: they have no reflection probe.
* **Mobile's mean without the GI scenes** goes from 0.035 to **0.028** levels. Outside GI and glow, no base scene is
  more than 0.37 levels from Forward+.
* **The Mobile groups:** `mobile_dfg`'s `probe_room` and `lights` were re-blessed and are now within a level of
  Forward+'s goldens. Every other Mobile golden is unchanged. `mobile_clusters` has the same two scenes without the
  float buffers, and they keep stock's probes.

No GPU here, so the cost is counted, not measured. The reflection atlas doubles in size, from 4 to 8 bytes a texel:
about 22 MiB more for the default atlas (64 probes of 256², with their levels), about 6 MiB at the mobile platforms'
default of 128².

The suite: 315 of 316 scenes identical to their goldens (`mobile_dfg`'s `probe_room` and `lights` re-blessed) and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the other
Mobile groups included; the release template's pictures identical to the editor build's; no errors; 102 minutes.

## Decision

KEEP, in the same option: it is what the option is for, Mobile's light stored as Forward+ stores it. With it, Mobile's
reflection probes are Forward+'s.

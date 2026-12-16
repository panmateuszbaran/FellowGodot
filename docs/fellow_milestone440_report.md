# FellowEngine — milestone 440 report (Mobile's reflection probes as Forward+'s)

Status: **FINAL** (2026-12-15). Branch `fellow/geometry`. Decision 0598. The cloud container; no GPU.

## What

After milestone 439, `probe_room` was 0.31 levels from Forward+. Its metal ball and box reflected the room about 27
levels too bright.

Mobile draws a reflection probe's faces at the light's own scale and stores them in a 10-bit atlas, which clips at 1.0.
Its scene shader reads the atlas times 2. That factor is meant for textures holding half the light, as Mobile's sky
does. So a probe came back twice as bright wherever the clip had not already capped it.

**The change (decision 0598):** with `rendering/fellow/post/mobile_float_buffers` on, the reflection atlas is in half
floats too, and probes are read without the 2, as the sky already was with this option.

The half-float atlas alone made `probe_room` slightly worse (0.310 → 0.341): without the clip, the doubled reflections
were brighter still. The factor of 2 was the cause.

## Measurements

Mobile with its five options on, levels from Forward+:

| scene | before | **after** |
|---|---:|---:|
| `probe_room` | 0.31 | **0.00** |
| `lights` | 0.08 | **0.00** |

* The other 59 base scenes measure exactly as before.
* Mobile's mean without the GI scenes went from 0.035 to 0.028.
* `mobile_dfg/probe_room` and `mobile_dfg/lights` were re-blessed. Every other Mobile golden is unchanged.

**Cost:** not measured, no GPU. The reflection atlas takes twice the memory: about 22 MiB more at the default size,
about 6 MiB at the mobile platforms' default.

**The suite:** 315 of 316 scenes identical to their goldens (`mobile_dfg`'s `probe_room` and `lights` re-blessed) and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the other
Mobile groups included; the release template's pictures identical to the editor build's; no errors; 102 minutes.

## Next

What is left on Mobile outside GI:
* `glow_levels` (0.61): the raster glow.
* `materials` (0.33): mostly the glow too.
* `water` (0.19), `impostors` (0.17), `sun_shafts` (0.09).
* Everything else is under 0.06.

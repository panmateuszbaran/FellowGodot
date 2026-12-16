# FellowEngine — milestone 441 report (Forward+'s glow on Mobile)

Status: **FINAL** (2026-12-16). Branch `fellow/geometry`. Decision 0599. The cloud container; no GPU.

## What

After milestone 440 the largest gap between Mobile and Forward+ outside GI was `glow_levels` (0.61 levels): an emissive
sun's halo narrower on Mobile. The two renderers make glow differently:
* **Forward+** blurs each level from the one above with a 9 × 9 compute gaussian. Its tonemapper adds the levels with
  their weights.
* **Mobile** blurs a chain down and back up with 4-tap kernels, and its tonemapper reads the result.

**The change (decision 0599):** `rendering/fellow/post/mobile_glow`, off by default.
* Mobile makes Forward+'s glow levels, each with a raster pass of the compute glow's arithmetic: its kernel, summing
  order, edge clamp, and the first pass's tonemapping, threshold, bloom, cap and auto exposure.
* Mobile's tonemapper gathers the levels as Forward+'s does, bicubic upscaling included.

## Measurements

Mobile with its options on, levels from Forward+:

| scene | before | **after** |
|---|---:|---:|
| `glow_levels` | 0.61 | **0.00** (pixel for pixel) |
| `background_color` | 0.06 | **0.00** (pixel for pixel) |
| `materials` | 0.33 | **0.25** |

* The other 58 base scenes measure exactly as before.
* Mobile's mean without the GI scenes went from 0.028 to **0.015**.
* 39 of 61 scenes are within half a thousandth of a level of Forward+, 8 pixel for pixel.
* `materials` keeps the screen-space reflections, ambient occlusion and indirect light that Forward+ draws and Mobile
  does not have.

**Cost:** not measured, no GPU. Each pixel of each glow level reads 81 taps, against 4 down and 4 up in stock's chain.
The tonemapper reads each weighted level.

**The suite:** 318 of 319 scenes (3 new: the `mobile_glow` group) identical to their goldens and `gi_cover` 1 level off
in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the Mobile groups included (their
tonemapper's larger push constants change no pixel); the release template's pictures identical to the editor build's; no
errors; 102 minutes.

## Mobile after milestones 435-441

With its six options, Mobile is 0.015 levels from Forward+ outside the four GI scenes, against 2.88 at milestone 434.
What is left:
* Forward+-only features: GI, and the screen-space reflections, ambient occlusion and indirect light (`materials`);
* `water` (0.19), `impostors` (0.17), `sun_shafts` (0.09);
* everything else under 0.06.

The options' cost on a real GPU is job m440g, queued on the laptop: it waits for the queue's runner.

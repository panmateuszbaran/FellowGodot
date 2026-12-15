# FellowEngine — milestone 438 report (Forward+'s environment BRDF on Mobile)

Status: **FINAL** (2026-12-15). Branch `fellow/geometry`. Decision 0596. The cloud container; no GPU.

## What

After milestone 437, Mobile's largest gaps from Forward+ outside the GI scenes were in reflections:
* `glossy_horizon` (2.97 levels), 17 levels brighter just below the horizon;
* `ripples` (2.00), `background_color` (1.09).

More samples in Mobile's radiance filter changed nothing. The difference is in what scales a reflection:
* **Forward+** reads the environment BRDF from a DFG table and adds multiscatter energy compensation, also to the lights'
  specular.
* **Mobile** uses Lazarov's analytic fit, too bright at grazing angles, and has no compensation.

**The change (decision 0596):** `rendering/fellow/shading/mobile_dfg`, off by default.
* Mobile integrates Forward+'s DFG table once at start-up, with Forward+'s compute shader.
* It reads the table as Forward+ does.
* It applies Forward+'s energy compensation to the reflections and to the directional, omni, spot and area lights.

## Measurements

Mobile with its fog, clusters, float buffers and gaussian mips on, levels from Forward+:

| scene | before | **after** |
|---|---:|---:|
| `glossy_horizon` | 2.97 | **0.00** |
| `ripples` | 2.00 | **0.00** |
| `blades` | 1.18 | **0.05** |
| `background_color` | 1.09 | **0.06** |
| `lightning` | 0.82 | **0.00** |
| `terrain` | 0.71 | **0.00** |
| `water` | 0.72 | **0.19** |

* 57 of the 61 base scenes are closer. `gi_cover`, a GI scene, is 0.39 further.
* Mobile's mean without the GI scenes went from 0.48 to **0.04**.
* 35 scenes are within half a thousandth of a level of Forward+'s picture. Every scene outside GI is within 1 level.

The milestones since 435 add up. With all five Mobile options, Mobile went from 2.88 levels from Forward+ to 0.04:
* `post/volumetric_fog/mobile`;
* `lights/mobile_clusters`;
* `post/mobile_float_buffers`;
* `post/mobile_gaussian_mips`;
* `shading/mobile_dfg`.

**Cost:** not measured, no GPU. The table is made once at start-up. Each pixel reads it once instead of evaluating the
fit.

**The suite:** 312 of 313 scenes (7 new: the `mobile_dfg` group) identical to their goldens and `gi_cover` 1 level off
in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the Mobile groups included; the
release template's pictures identical to the editor build's; no errors; 101 minutes.

## Next

What is left on Mobile:
* `glow_levels` (0.61): Mobile's raster glow, a different algorithm from Forward+'s.
* `decals` (0.37), `materials` (0.33), `probe_room` (0.31), `water` (0.19), `impostors` (0.17).
* The GI scenes, which Mobile does not draw.

The owner's open decision now covers Mobile too: which of these options to turn on by default.

# 0596 — the Mobile renderer's environment BRDF from Forward+'s DFG table

Status: **KEEP** (`shading/mobile_dfg`, off, start-up) · Branch `fellow/geometry` · Code:
* `servers/rendering/renderer_rd/forward_mobile/render_forward_mobile.{h,cpp}`: the DFG table integrated once at
  start-up by Forward+'s compute shader (`integrate_dfg.glsl`), bound at set 0, binding 18, and the shader define;
* `servers/rendering/renderer_rd/shaders/forward_mobile/scene_forward_mobile{,_inc}.glsl`: the environment BRDF from
  the table and the energy compensation passed to the lights (`FELLOW_MOBILE_DFG`);
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `mobile_dfg` group.

## Problem

After milestone 437 the largest gaps between Mobile and Forward+ outside the GI scenes were in reflections:
* `glossy_horizon` (2.97 levels): a glossy floor reflecting a sky, 17 levels brighter on Mobile just below the horizon
  and up to 3 darker further down;
* `ripples` (2.00), `background_color` (1.09), `water` (0.72): reflections of the sky.

The radiance and its filtering did not cause it: 128 samples in Mobile's radiance filter instead of 32 changed
`glossy_horizon` by less than a thousandth of a level. The cause is what scales the reflection:
* **Forward+** reads the split-sum environment BRDF from its DFG table (`prefiltered_dfg()`, 128 × 128, integrated at
  start-up). It multiplies the reflection by Filament's multiscatter energy compensation, `1 + f0 (1 / DFG.y − 1)`. It
  passes the same compensation to the lights' specular.
* **Mobile** uses Lazarov's analytic fit of the BRDF (Karis's `EnvBRDFApprox`), which is too bright at grazing angles.
  It has no compensation, so its lights get 1.

Mobile has no DFG table: Forward+ makes it.

## Change

`rendering/fellow/shading/mobile_dfg` (off, read at start-up). With it:
* **The table.** At start-up Mobile integrates Forward+'s DFG table with the same compute shader, 128 × 128 in half
  floats, and binds it to the scene shader's set 0 at binding 18.
* **The reflections.** The shader scales the reflections of the sky and of reflection probes as Forward+ does:
  `(f90 − f0) DFG.x + f0 DFG.y`, read at the pixel's `N·V` and roughness, times the energy compensation.
* **The lights.** The compensation goes to the directional, omni, spot and area lights, in place of 1, as on Forward+.

Off, the shader is stock's after preprocessing: the analytic fit and a compensation of `hvec3(1.0)`. No table is made.

## Measurements

Every base scene on Mobile (lavapipe, full precision, its volumetric fog, light clusters, float buffers and gaussian
mips on) against Forward+'s goldens, levels mean (pixels more than 16 levels off):

| scene | before | with this option |
|---|---:|---:|
| `glossy_horizon` | 2.974 (10 383) | **0.000** (0) |
| `ripples` | 2.003 (0) | **0.000** (0) |
| `blades` | 1.177 (280) | **0.054** (280) |
| `rain` | 1.142 (0) | **0.000** (0) |
| `background_color` | 1.089 (66) | **0.059** (89) |
| `lightning` | 0.817 (0) | **0.000** (0) |
| `water` | 0.724 (199) | **0.187** (0) |
| `terrain` | 0.705 (0) | **0.000** (0) |
| `shadows` | 0.698 (0) | **0.000** (0) |
| `probe_room` | 0.656 (1 172) | **0.310** (1 424) |
| `materials` | 0.473 (554) | **0.331** (537) |

* **57 of the 61 scenes are closer.** `gi_cover`, a GI scene that Mobile does not draw, is 0.39 further. `glow_levels`
  (0.607 → 0.609), `screen_light` (already identical) and `snow_tracks` (0.010 → 0.000) move by a hundredth or less.
* **Mobile's mean without the GI scenes** goes from 0.482 to **0.041** levels. 35 scenes are within half a thousandth of
  a level of Forward+'s picture, and 6 are identical pixel for pixel. Every scene outside the GI ones is within
  1 level.
* **The rest:** `glow_levels` (0.61; Mobile's raster glow), `decals` (0.37), `materials` (0.33), `probe_room` (0.31),
  `water` (0.19), `impostors` (0.17). Everything else is under 0.1.
* **Why so much at once.** The fit differs from the table everywhere a surface is specular, and Mobile's lights lacked
  the compensation. The milestones before this one had already removed the other differences: the light clusters
  (0593), the float buffers (0594), the area lights' blur (0595), Compatibility's shared fixes. So most scenes are now
  Forward+'s picture.

No GPU here, so the cost is counted, not measured. The table is made once, from a 128 × 128 dispatch. Each pixel reads
the table once (one bilinear tap of a 128 KiB texture) instead of evaluating the fit.

The suite: 312 of 313 scenes (7 new: the `mobile_dfg` group) identical to their goldens and `gi_cover` 1 level off in
0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the Mobile groups included; the release
template's pictures identical to the editor build's; no errors; 101 minutes.

## Decision

KEEP, off by default: Mobile's fit is Godot's choice for phones, and the option changes every specular surface. With
it, Mobile's reflections and specular light are Forward+'s.

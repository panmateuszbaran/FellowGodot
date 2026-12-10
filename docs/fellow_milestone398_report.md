# FellowEngine — milestone 398 report (Compatibility's default material)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0555. The cloud container; no GPU.

## What

The m397 gap analysis's survey left `shadows`, `geometry` and `instances` 23 levels from Forward+ on Compatibility, a
white ground darker there even with milestone 395's linear sum. It was not the shadows (off, the same). It was the
ground's lack of a material. Stock's default shader writes `ALBEDO = 0.6` on every renderer, and Compatibility takes
ALBEDO as sRGB: 0.32 in linear light there, 0.6 elsewhere. Prototypes and tests built of meshes without materials draw
darker on the web's renderer.

`rendering/fellow/shading/compatibility_default_material` (off, start-up) writes 0.6 in linear light there (0.7978
encoded).

## Checks

All 49 base scenes on Compatibility with milestone 395's option, against Forward+, levels mean:

| scene | 395's option alone | with this one |
|---|---:|---:|
| `lightning` | 32.3 | **3.2** |
| `shadows` | 23.6 | **6.3** |
| `geometry`, `instances` | 23.4 | **7.3** |
| `fire` | 19.9 | **6.9** |
| `lights` | 10.7 | **8.4** |
| `soft_lights` | 21.1 | 38.5 |
| `weather_gi` | 20.0 | 43.0 |

* 38 scenes are unchanged (every surface has a material). 29 are now within 8 levels of Forward+, against 24.
* `soft_lights` and `weather_gi` move away. Compatibility lacks their sphere lights' shaping, the clouds' shadow and
  the GI, and that shows more on surfaces of the right albedo.
* The whole suite: 139 scenes (`shadows`, `geometry` and `lightning` in `compatibility_linear` new), 138 identical,
  `gi_cover` 1 level off in 0.08 % of its pixels (its known variation), no errors; on llvmpipe and lavapipe in 31.9
  minutes.

## Next

* Whether milestones 395's and 398's options should be on by default (the owner's call): together they draw
  Compatibility's light and colours as Forward+'s.

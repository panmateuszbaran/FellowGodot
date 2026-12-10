# 0555 — the Compatibility renderer's default material

Status: **KEEP** (`shading/compatibility_default_material`, off) · Branch `fellow/geometry` · Code:
`drivers/gles3/rasterizer_scene_gles3.cpp` (the default shader's code), `servers/rendering/fellow_settings.{h,cpp}` ·
Check: the regression suite's `compatibility_linear` group (the option on, `shadows`, `geometry`, `lightning` new)

## Problem

The m397 gap analysis's survey found three scenes 23 levels from Forward+ on Compatibility even with decision 0552's
linear sum: `shadows`, `geometry` and `instances`, a white ground under one sun. Two tests in the same scene parted the
causes:
* **Not the shadows.** With the sun's shadows off the Compatibility ground draws the same (179 against Forward+'s
  214).
* **The default material.** With a white StandardMaterial3D on it the two renderers draw 253 and 249.

The ground had no material, so it was drawn with the renderer's default material. Stock gives every renderer the same
default shader (`ALBEDO = vec3(0.6); ROUGHNESS = 0.8; METALLIC = 0.2;`). Compatibility takes ALBEDO as sRGB (decision
0553), so its default material is 0.32 in linear light, against 0.6 on Forward+ and Mobile. A scene built from meshes
without materials (prototypes, tests, half of this suite) draws darker there.

## Change

`rendering/fellow/shading/compatibility_default_material` (off, read at start-up) gives the Compatibility renderer's
default shader `ALBEDO = vec3(0.7978)`: 0.6 in linear light, encoded, so that the scene shader's conversion gives the
other renderers' 0.6. Off, its code is stock's.

## Measurements

All 49 base scenes on Compatibility (llvmpipe), with decision 0552's option on, against Forward+'s goldens (lavapipe),
levels mean (pixels more than 16 off):

| scene | 0552 alone | with this option |
|---|---:|---:|
| `lightning` | 32.299 (88 422) | **3.213** (47) |
| `shadows` | 23.634 (106 324) | **6.316** (5 056) |
| `geometry`, `instances` | 23.369 (102 580) | **7.340** (13 141) |
| `fire` | 19.916 (84 310) | **6.853** (16 959) |
| `lights` | 10.655 (61 022) | **8.397** (38 708) |
| `materials`, `rain`, `snow` | 21.1, 15.6, 6.2 | 20.6, 15.4, 6.1 |
| `soft_lights` | 21.080 | 38.463 |
| `weather_gi` | 19.974 | 42.951 |

* **38 scenes are unchanged:** every surface in them has a material.
* **Within 8 levels of Forward+:** 29 of the 49 scenes, where decision 0552 alone left 24. Within 12 levels: 34, where
  it left 29.
* **`soft_lights` and `weather_gi` get worse** because Compatibility lacks something that darkens them on Forward+.
  `weather_gi` lacks the clouds' shadow and the GI. `soft_lights` lacks the soft (sphere) lights' shaping, and its
  several lights' later passes still add in sRGB. Their default-material surfaces now have the right albedo, and what
  was missing shows more. This is the same situation as decision 0553's terrain.
* **The suite.** `compatibility_linear` now has this option too, and `shadows`, `geometry` and `lightning`.
* **The whole suite:** 139 scenes (`shadows`, `geometry` and `lightning` in `compatibility_linear` new), 138 identical,
  `gi_cover` 1 level off in 0.08 % of its pixels (its known variation), no errors; on llvmpipe and lavapipe in 31.9
  minutes.

## Decision

KEEP, off by default as decision 0552's option is. Together they draw Compatibility's lighting and default colours as
Forward+'s. Whether both should be on by default is the owner's call: they change most Compatibility pictures, towards
Forward+.

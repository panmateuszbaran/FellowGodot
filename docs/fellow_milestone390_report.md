# FellowEngine — milestone 390 report (FellowEngine's samplers above a stage's texture units)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0547. The cloud container; no GPU.

## What

Weather on surfaces on Compatibility (wet streets, puddles, snow on the web) needs more samplers in the scene shader.
Before adding them, I checked where the existing ones sit, and found a bug.

The Compatibility renderer counts stock's samplers down from the fragment stage's limit and a material's textures up
from zero. On WebGL 2 and most phones the limit is 16 units. The wind's two samplers (milestones 365 and 368) were
stock's `-12` and `-13`, which on such a device are units 4 and 3: a material's fourth and fifth textures. A plant's
StandardMaterial3D with a normal map and AO has five textures. The wind then read the gust field from the AO texture,
and the plants barely bent. llvmpipe has 32 units, so no check could show it.

Changes:
* **FellowEngine's samplers now sit at the top of the units both stages share** (at least 32; 192 on llvmpipe). OpenGL
  ES and WebGL let a stage use any unit below that, so these units are above both stock's and any material's.
  `texunit:-1025` names the top unit in a GLES3 shader; the renderer binds through `Config::fellow_texunit()`.
* **`rendering/fellow/debug/gl_texture_units` (16)** gives a desktop a web browser's limits, to see what such a device
  draws.

## Checks

| five-texture plants in the wind, 16 units against the driver's | levels, mean | pixels more than 16 off |
|---|---:|---:|
| before | 3.806 | 6 525 |
| now | **0.000** | **0** |

* New suite scene `wind_textured`, and group `compatibility_units`. That group draws five Compatibility scenes with 16
  units, and each must equal the picture with the driver's units. All five do.
* **Found: FellowTerrain3D does not fit 16 units.** Its material has 22 samplers: nine layers' albedo and normal
  textures, and four maps. With 16 units they collide with stock's, and the ground drew grey. A real device would not
  link the shader. Layers in texture arrays would fix this; that is a milestone of its own.
* The whole suite: 106 scenes (the five of `compatibility_units` and `compatibility/wind_textured` new), 105 identical,
  `base/gi_cover` 1 level off in 0.08 % of its pixels, within its known tolerance; 26 minutes.

## Next

* Weather on surfaces on Compatibility: its samplers can now go above the stage's limit without taking a material's.
* The terrain's layers as texture arrays, so the terrain draws on the web.

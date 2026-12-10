# FellowEngine — milestone 396 report (the terrain's albedo on Compatibility)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0553. The cloud container; no GPU.

## What

Milestone 395 found the terrain darker on the Compatibility renderer than on Forward+. The cause is how Compatibility
handles a material's colours:
* it does not decode `source_color` textures or colours before the material's code;
* it converts ALBEDO from sRGB to linear after it.

StandardMaterial3D passes its colours straight through and draws alike everywhere. A shader that computes its albedo in
linear light draws darker: `ALBEDO = vec3(0.2)` comes out 124 on Forward+ and 50 on Compatibility.

The terrain's shader blends its layers in linear light. On Compatibility it now decodes the layers' texels and encodes
the sum back to sRGB, behind `#if CURRENT_RENDERER == RENDERER_COMPATIBILITY`. Forward+ and Mobile are unchanged.

## Checks

| a flat terrain beside a plane of the same colour (`terrain_albedo`, new) | the terrain's colour |
|---|---|
| Forward+ | 88.7, 80.1, 78.5 |
| Compatibility before | 66.2, 59.7, 61.7 |
| Compatibility now | **88.3, 79.8, 77.6** |

The suite's terrain scenes, against Forward+, levels mean:

| scene | stock | now | now, with milestone 395's option |
|---|---:|---:|---:|
| `terrain` | 16.2 | 25.8 | **5.1** |
| `impostors` | 27.2 | 38.5 | **5.5** |

* **With stock's sRGB sum** (milestone 395's option off), the terrain is now as bright as everything else in the frame.
  All of it is too bright, so these scenes move away from Forward+. With the option the whole frame matches.
* The whole suite: 133 scenes (`base/terrain_albedo`, `compatibility/terrain_albedo`,
  `compatibility_units/terrain_albedo` and two in `compatibility_linear` new; the terrain scenes' Compatibility goldens
  blessed again), 132 identical, `base/gi_cover` 1 level off in 0.08 % of its pixels, within its known tolerance;
  Forward+'s and Mobile's terrain scenes unchanged; 29 minutes.

## Next

* FellowEngine's other code shaders on Compatibility, each against its scene: the water, the burning objects' ash, the
  hair, the interiors' dirt.

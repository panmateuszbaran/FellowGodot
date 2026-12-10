# FellowEngine — milestone 397 report (the interiors' colours on Compatibility)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0554. The cloud container; no GPU.

## What

Milestone 396 found that the Compatibility renderer takes a material's colours in sRGB: it does not decode
`source_color`
colours or textures, and it converts ALBEDO and EMISSION after the material's code. Shaders that work in linear light
come out too dark there.

FellowInteriorMaterial3D, the rooms behind a building's windows, is one: its rooms were dark on Compatibility.
* **A shared snippet** for FellowEngine's shading-language shaders, `FELLOW_COMPATIBILITY_COLOR_GLSL`. Its
  `FELLOW_COLOR_IN()` and `FELLOW_COLOR_OUT()` decode colours and encode results on Compatibility, and do nothing
  elsewhere.
* **The interior shader** uses it for its three colours and its output.
* **The preprocessor.** This shader is a RenderingServer shader, so its code now goes through the shader preprocessor
  first, as a Shader resource's does.

## Checks

| `interiors` on Compatibility, against Forward+, levels mean | stock sum | milestone 395's option |
|---|---:|---:|
| before | 31.0 | 13.1 |
| after | **24.8** | **4.5** |

* With milestone 395's option, the rooms (the lamp-lit bedroom, the curtains, the shop's drapes) look as on Forward+.
* Forward+'s picture is unchanged.
* The whole suite: 136 scenes (`interiors` in three Compatibility groups new), 134 identical, `gi_cover` 1 level off in
  0.08 % of its pixels in `base` and `sdfgi_gather`, within its known tolerance; Forward+'s and Mobile's `interiors`
  unchanged; 30 minutes.

## Next

* The same snippet for the burning objects' ash, the hair, the lightning and the rain's drops, each against its scene.
* The FFT water on Compatibility: its waves are compute, so it draws a flat surface there.

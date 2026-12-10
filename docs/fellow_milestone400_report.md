# FellowEngine — milestone 400 report (area lights' textures on Compatibility)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0557. The cloud container; no GPU.

## What

An AreaLight3D's texture colours its light with a picture: FellowEngine's screens light a room with what they show.
Stock's Compatibility renderer does not implement it, so on the web the screen lights the room white.

`rendering/fellow/lights/compatibility_area_textures` (off) fixes that:
* **The array.** Each area light's texture goes into a texture array, as milestone 399's projectors do. The array has up
  to 8 mip levels, made as the other renderers make their area light atlas's: their Gaussian on the stored values, each
  level then decoded.
* **The read.** The area light's evaluation reads the array as theirs reads the atlas: the point on the light each
  surface faces, and a level from its distance to it.

## Checks

* **`screen_light`** against Forward+ (Compatibility with milestones 395's and 398's options): 57.9 → **2.3** levels
  mean
  (79 296 → 1 658 pixels more than 16 off).
* **Without its texture** the area light was already 0.3 levels from Forward+.
* **The first version** left the mip levels encoded (33.7 levels). Reading the other renderers' copy again showed that
  it decodes each level.
* **The whole suite:** 145 scenes (`compatibility_area_textures` and `compatibility_area_textures_units` new), 143
  identical, `gi_cover` 1 level off in 0.08 % and 0.10 % of its pixels in `base` and `sdfgi_gather` (its known
  variation), the units group's picture identical to `compatibility_area_textures`', no errors; decision 0556's
  projector groups and every other Compatibility group unchanged; 28 minutes.

## The light on Compatibility, milestones 395-400

Each scene against Forward+ (levels mean), before and after the milestone's option, with the earlier options on:

| scene | milestone | before | after |
|---|---|---:|---:|
| `snow_tracks` | 395 (linear sum) | 39.6 | 0.2 |
| `lightning` | 398 (default material) | 32.3 | 3.2 |
| `shadows` | 398 | 23.6 | 6.3 |
| `ies_lights` | 399 (projectors) | 83.1 | 18.9 |
| `light_function` | 399 | 28.9 | 1.4 |
| `screen_light` | 400 (area textures) | 57.9 | 2.3 |

## Next

* **Every shadowed light summed in linear light** (`ies_lights`' rest, `soft_lights`, `lights`): a float buffer, or an
  sRGB render target.
* **The sun's light function** (`sun_function`, 24.2 levels) on Compatibility.

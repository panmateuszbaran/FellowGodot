# FellowEngine — milestone 401 report (the sun's light function on Compatibility)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0558. The cloud container; no GPU.

## What

A FellowLightFunction3D repeats a texture over a directional light's plane: a canopy's dappled shadow, clouds' shadows
drifting over the ground. Forward+ and Mobile draw it; on Compatibility it did nothing.

`rendering/fellow/lights/compatibility_light_function` (off) draws it there.
* **The texture** goes into an sRGB texture array, milestone 399's code in a third kind.
* **The plane** goes into FellowEngine's block: its axes, the camera's place and the light's index.
* **The read.** The scene shader multiplies the light function into the sun's colour, in the base pass and in the
  shadowed light's pass.

## Checks

* **`sun_function`** against Forward+ (Compatibility with milestones 395's and 398's options): 24.2 → **0.8** levels
  mean. 98 521 → 19 pixels are more than 16 levels off.
* **Without its light function** the scene was already within 0.7 levels.
* **The first two versions decoded the texture as sRGB** and drew the canopy too dark (18.5 levels). A NoiseTexture2D is
  L8, which the other renderers have no sRGB view for: they read it as stored. The array now follows their choice,
  format by format.
* **The whole suite:** 147 scenes (`compatibility_light_function` and `compatibility_light_function_units` new), 146
  identical, `gi_cover` 1 level off in 0.08 % of its pixels (its known variation), the units group's picture identical
  to `compatibility_light_function`', no errors; decisions 0556's and 0557's groups and every other Compatibility group
  unchanged; 29 minutes.

## Next

* **Every shadowed light summed in linear light** (the rest of `ies_lights`, `soft_lights`, `lights`).
* **What a phone and a browser pay** for milestones 399-401's arrays and copies (the RTX and a phone, when allowed).

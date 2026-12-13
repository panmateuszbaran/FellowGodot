# 0575 — FellowRain3D's rainbow on the Compatibility renderer

Status: **KEEP** (FellowRain3D's `rainbow`, a node's feature: nothing without a rain node showing one) · Branch
`fellow/geometry` · Code:
* `servers/rendering/fellow_rainbow_table.{h,cpp}` (new): the bows' table, moved out of the RenderingDevice renderers'
  `FellowRainbow` so that both renderers share it;
* `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`: the table's texture, the frame's parameters, the draws' choice;
* `drivers/gles3/shaders/scene.glsl`, `sky.glsl`, `fellow_weather_block_inc.glsl`,
  `servers/rendering/fellow_compatibility_wind.h`: the bows added;
* `modules/fellow_fluid/fellow_rain_3d.cpp`: the rain's rainbow passed to Compatibility.

Check: the regression suite's Compatibility groups with `rain`.

## Problem

Decision 0134 gave FellowRain3D rainbows: sunlight refracted by falling rain, the primary bow at about 42° from the
point opposite the sun and the secondary at about 51°. Forward+ adds them to its colour buffer after the opaque pass in
a compute pass; the Mobile renderer since milestone 376 in a raster pass. Compatibility, the renderer of the web and of
older phones, drew none: the suite's `rain` scene, with every Compatibility option on, was 7.6 levels from Forward+
(5.0 with milestone 417's linear sky), its two bows missing.

Compatibility has no colour buffer in linear light to add to after the opaque pass: each draw tone maps and encodes its
own pixels.

## Change

The bows are added where Compatibility adds its fog, inside the draws, before tone mapping:
* **The opaque draws' base pass** adds `fellow_rainbow(vertex)`: the angle between the pixel's direction and the point
  opposite the sun picks the bows' colour from the table, faded at the table's ends, times the light, times the rain
  between the camera and the surface (`1 - exp(-distance × ln 2 / 150 m)`), as `fellow_rainbow_inc.glsl` computes it.
  After the depth fog and the volumetric fog, as the other renderers add it over them.
* **The sky** adds it with the rain all the way (`sky.glsl`, `FELLOW_RAINBOW`).

The parameters are the other renderers': the first directional light that lights the scene, above the horizon; its light
in the same units (π, or the physical units, and the camera's exposure normalization) times 0.12 times the node's
`rainbow` (at most 4). They go into FellowEngine's block (the anti-sun in view space) and the sky's uniforms (in world
space). The table (512 RGBA16F texels, 30° to 60°) is made once a rain node can show a bow, as the other renderers make
their pass (decision 0169), and sits on FellowEngine's fourteenth unit from the top. An opaque draw adds the bow where
its textures and stock's samplers leave a unit of the fragment stage.

Not in reflection probes, nor with several views; the clouds' shadow on the bow (decision 0133) has no counterpart on
Compatibility.

The table's code moved to `servers/rendering/fellow_rainbow_table.cpp` unchanged (the same doubles, then halves):
Forward+'s and Mobile's pictures are identical.

## Measurements

MEASUREMENTS

The suite: SUITE_LINE

## Decision

KEEP: FellowRain3D's bows on Compatibility, as its weather on surfaces (decision 0548).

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
with the move alone Forward+'s and Mobile's pictures were identical. Comparing the renderers showed their pass reading
a surface's distance wrong, no bow over any surface: decision 0576 corrects it.

## Measurements

The suite's `rain` scene (lavapipe: a shower with the sun 45° up behind the camera, the bows over the sky and, faint,
over the wet ground), Compatibility against Forward+'s picture (with decision 0576's correction):

| Compatibility's options | without the bow | **with it** |
|---|---:|---:|
| none (`compatibility`) | 40.8 | **37.0** |
| `compatibility_linear` | 15.2 | **11.3** |
| `compatibility_multiscatter` | 7.8 | **3.5** |
| every option, linear sky (`compatibility_linear_sky`) | 5.1 | **1.17** |

With every option the pixels more than 16 levels off go from 13 950 to 3 703, nearly all of them on the drops, which
the renderers' particles do not draw alike. Without the options the rest is the wet ground in stock's sRGB light.

The draws keep the bow's code once a rain node can show one (decision 0161's stable bits, `frame/stable_scene_bits`):
without a bow its light and anti-sun are 0, no direction falls in the table, and the pixels are the same. The suite's
snow scenes on Compatibility (`snow_patches`, `snow_tracks`: a rain node with its rainbow on, no bow) are unchanged
with it. So that the materials do not compile again as the sun comes out after the rain, as the weather's code stays
(decision 0548).

Each opaque pixel then pays an arc cosine and a comparison while a rain node with a rainbow is in the scene; inside
the bows a table sample more. No GPU here: not measured.

The suite: 214 of 216 scenes (1 new: `rain` in `compatibility_linear_sky`; `rain` re-blessed in `base`, `render_thread`,
`mobile` and the four Compatibility groups that had it) identical to their goldens and `gi_cover` 1 level off in
0.08-0.1 % of its pixels in `base` and `sdfgi_gather` (SDFGI's known variation; in `sdfgi_gather` the release template's
too, 0.02 %); the release template's other pictures identical to the editor build's; no errors; 81 minutes.

## Decision

KEEP: FellowRain3D's bows on Compatibility, as its weather on surfaces (decision 0548).

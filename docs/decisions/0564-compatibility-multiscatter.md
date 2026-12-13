# 0564 — the specular light's environment BRDF and multiscattering on the Compatibility renderer

Status: **KEEP** (`shading/compatibility_multiscatter`, off, start-up) · Branch `fellow/geometry` · Code:
`drivers/gles3/shaders/scene.glsl`, `drivers/gles3/rasterizer_scene_gles3.cpp` (the define),
`servers/rendering/fellow_settings.{h,cpp}` · Check: the regression suite's `compatibility_multiscatter` group,
`compatibility_all`

## Problem

Milestone 406 looked for why `probe_room` stays 7 levels from Forward+. A white metal ball with roughness 1 under the
sky, with no probe and no sun, came out on Compatibility at about 60 % of Forward+'s brightness: (92, 101, 121) against
(138, 149, 174).

The two renderers weigh image-based specular light differently:
* **Forward+ and Mobile.**
  * The environment BRDF comes from a DFG table, `(f90 - f0) x + f0 y`.
  * Filament's multiscattering compensation `1 + f0 (1 / y - 1)` multiplies it, and every light's specular term too.
  * A rough white metal therefore reflects all its light.
* **Compatibility.**
  * The environment BRDF is Lazarov's fit, with no compensation.
  * For f0 = 1 that fit sums to 0.45 at roughness 1, so a rough metal reflected about half.
  * For smooth surfaces it is up to 10 % darker than the table: 0.89 against 0.97-1.00 at roughness 0.2.

## Change

`rendering/fellow/shading/compatibility_multiscatter` (off, read at start-up; the scene shader's `FELLOW_MULTISCATTER`).
With it on:
* **The environment BRDF.** The scene shader has a 16 × 16 table (roughness, NdotV) of the same integral as the
  other renderers' DFG table: GGX importance sampling with height-correlated Smith visibility, 8 192 samples a value,
  computed offline. `x` is the part f90 scales, `y` the directional albedo. It is read with bilinear interpolation, once
  per fragment where f0 is computed.
* **The image-based specular light** is `compensation × ((f90 - f0) x + f0 y)`, as on Forward+, instead of Lazarov's
  `A f0 + B f90`.
* **Every light's specular term** is multiplied by the compensation `1 + f0 (1 / y - 1)`, as on Forward+.

Off, the shader is stock's.

## Measurements

Compatibility on llvmpipe against Forward+'s goldens on lavapipe, levels mean, with decisions 0552's, 0555's, 0562's and
0563's options on:

| | without | **with** |
|---|---:|---:|
| the rough white metal ball (its pixels' mean colour) | (92, 101, 121) | **(136, 148, 173)**; Forward+ (138, 149, 174) |
| `ripples` | 3.383 | **1.516** |
| `rain` | 8.531 | **7.622** |
| `blades` | 5.445 | **4.661** |
| `terrain` | 3.853 | **3.198** |
| `shadows` | 2.046 | **1.392** |
| the 51 base scenes, mean | 5.841 | **5.665** |
| within 8 / 4 / 2 levels | 42 / 32 / 8 | **43 / 33 / 11** |

* **Closer:** 37 base scenes.
* **Further:** 13. The most: `gi_cover` and `weather_gi` (+0.7 and +0.6; GI, which Compatibility does not draw),
  `soft_lights` (+0.44), `materials` (+0.37) and `water` (+0.18). Probably their lights' specular light was already
  brighter on Compatibility, and the compensation adds to it.
* **Compensation on image-based light only** was measured on five scenes:
  * `soft_lights`, `decals` and `interiors` came back to where they were;
  * `shadows` and `geometry` lost about a quarter of their gain.

  Applying it to the sun only made `decals` and `interiors` as with every light. The full form is Forward+'s, so it
  stays.
* **The first version** used Lazarov's sum `A + B` for the compensation. It overcompensates smooth surfaces by up to
  12 %: mean 5.782, `shadows` 1.464, `soft_lights` 2.071. The table replaced it.
* **An error in the first version:** the compensation's global variable sat inside a block that some of the shader's
  variants leave out, and those failed to compile (seen in `lightning` and `screen_light`). It now sits outside every
  such block, and the suite's Compatibility scenes compile without errors.
* **The suite's groups.**
  * `compatibility_multiscatter` holds `ripples`, `terrain`, `shadows`, `blades` and `rain`, with the four options
    before it.
  * `compatibility_all` has the option too. Its seven goldens were re-blessed, 0.05 to 0.82 levels from before.
* **The whole suite:** 175 scenes (`compatibility_multiscatter`'s 5 new, `compatibility_all`'s 7 re-blessed), 174
  identical; `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); the release template's pictures
  identical to the editor build's; no errors, every shader variant compiled; 61 minutes in two parts on the container's
  two cores (the first run of the Forward+ part was cut by a restart of the container and run again).
* **Cost.** Not measured: there is no GPU here. Per fragment: four reads of a 256-entry constant array and one
  interpolation; per light, one multiplication.

## Decision

KEEP, off as the other Compatibility options are. It is the other renderers' formula.

Limits:
* The table is computed here, not copied from the other renderers' DFG texture, and has a coarser grid.
* Sheen's own DFG term (Forward+'s `prefiltered_dfg(...).z`) is not part of it.

Milestone 419 (decision 0577): the table above was not Forward+'s integral, which uses the separable Smith-Schlick term
(`k = roughness² / 2`), and the Mobile renderer uses Lazarov's fit, not a table. Rough dielectrics at grazing angles were
up to 30 levels brighter than on Forward+. The table now holds Forward+'s lookup, by the square roots of roughness and
NdotV.

# FellowEngine — milestone 417 report (Compatibility's sky shaders in linear light)

Status: **FINAL** (2026-12-13). Branch `fellow/geometry`. Decision 0574. The cloud container; no GPU.

## What

The gap analysis after milestone 416 left 28 of the suite's 50 base scenes 2-6 levels from Forward+ on Compatibility,
most of them 2.4-3.6. They had nothing in common but their sky. Under the horizon Compatibility's procedural sky was
browner and darker; the sky alone was 3.9 levels from Forward+, while Forward+ and Mobile agreed.

**The cause.** The renderers run a sky shader in different spaces:
* Forward+ and Mobile upload a material's colours in linear light, read its `source_color` textures through sRGB views
  and take `COLOR` as linear.
* Compatibility uploads them as sRGB, samples the textures as stored, and linearizes `COLOR` after the shader's code
  (and after the sky's energy multiplier).

ProceduralSkyMaterial mixes its gradients in sRGB there, which comes out darker, and a panorama's energy multiplies its
sRGB values, which washes it out. The radiance cubemap is drawn by the same shader, so the sky's light on surfaces
differed too.

**The change.** `rendering/fellow/shading/compatibility_linear_sky` (off, start-up) gives Compatibility the other
renderers' semantics:
* a sky material's colours are linearized in its uniform buffer;
* its `source_color` textures are decoded where the shader samples them: each sampling call is wrapped in an exact sRGB
  decode when the shader is compiled;
* `COLOR` is taken as linear, the energy applied to it.

## Measurements

Compatibility with every option against Forward+'s golden, lavapipe:

| scene | stock's sky | **linear** |
|---|---:|---:|
| the default procedural sky alone | 3.908 | **0.975** |
| `sky_gradient` (new) | 3.696 | **1.106** |
| `sky_panorama` (new: a panorama at 1.5 times its energy) | 26.973 | **0.761** |

**Every base scene.** Of the 50 measured at milestone 416, 33 move closer to Forward+ and none further:

| | without | **with** |
|---|---:|---:|
| mean levels | 4.71 | **3.38** |
| under 2 | 14 | **34** |
| under 4 | 36 | **42** |
| under 8 | 45 | **46** |

The largest moves are `hair` 7.7 → 3.5, `fire` 4.8 → 2.1, `traversal` 3.5 → 0.6, `cloth` 3.2 → 0.5, `crowd` 3.2 →
0.6 and `rain` 7.6 → 5.0. Over all 54 base scenes: 38 within 2 levels, 3.17 on average.

**Cost:** not measured, no GPU. An sRGB decode per sample of a sky's colour texture; nothing otherwise.

**The suite:** 214 of 215 scenes (14 new: `sky_gradient` and `sky_panorama` in `base` and `compatibility_all`, the
`compatibility_linear_sky` group's 10) identical to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels
(SDFGI's known variation); the release template's pictures identical to the editor build's; no errors; 80 minutes.

## Next

* **GI on Compatibility**, the widest gap left (17-37 levels).
* **The radiance cubemap's filtering**: a rough metal under a colourful panorama is more saturated than on Forward+.
* **Area lights** in the light grid and the fog.
* **Defaults (the owner's call):** whether the Compatibility options should be on by default.

# FellowEngine — milestone 425 report (the exact sRGB curves on Compatibility)

Status: **FINAL** (2026-12-14). Branch `fellow/geometry`. Decision 0583. The cloud container; no GPU.

## What

The Compatibility renderer converts between linear light and sRGB in its shaders, with fast approximations:
* **The encoding** has no linear segment near black. It turns colours darker than about 3 levels of 255 black and
  darkens those up to about 10.
* **The decoding**, a cubic, gives 0.01 a quarter of its light.

Forward+, Mobile and the GPU's sRGB formats use the exact curves. Milestone 424 drew background colours through the
shaders, so the near-black backgrounds went darker, and so did every near-black surface.

**The change (decision 0583).** `rendering/fellow/shading/compatibility_exact_srgb` (off, start-up): the exact curves.
They apply in these places:
* `tonemap_inc.glsl`, and so the scene, sky, post-processing and FellowEngine's passes;
* the copy and radiance filtering shaders, which keep their own copies;
* every code that undoes the renderer's curves: user shaders through `FELLOW_COMPATIBILITY_EXACT_SRGB`, FellowWater3D,
  StandardMaterial3D's refraction in linear light, and VisualShader's sRGB nodes.

## Measurements

The base scenes, every Compatibility option, against Forward+'s goldens:

| scene | without | **with** |
|---|---:|---:|
| `light_function` | 1.58 | **0.59** |
| `shadowed_street` | 1.06 | **0.77** |
| `ies_fog` | 0.88 | **0.65** |
| `ies_lights` | 0.57 | **0.41** |
| `lightning` | 0.20 | **0.07** |
| average (without GI) | 2.47 (0.91) | **2.43 (0.87)** |

* 10 scenes come closer and none goes further.
* The four scenes milestone 424 took further are now closer to Forward+ than before it, but `ies_lights`, which is 0.07
  further.

On stock Compatibility alone, 11 of 17 scenes come closer and 4 go further, by 0.46 at most. Without linear materials,
`refraction`'s ground moves by a level in rounding (0.26 → 0.30).

**Cost:** not measured, no GPU. A select and a multiplication more per conversion.

**The suite:** 258 of 260 scenes (10 new: the `compatibility_exact_srgb` and `compatibility_exact_srgb_hdr_screen`
groups) identical to their goldens; `gi_cover` 1 level off in 0.08 % of its pixels and its `sdfgi_gather` picture in
0.11 % (SDFGI's known variation; the release template's 1 level from the editor build's in 0.02 %); every other picture
unchanged; the release template's other pictures identical to the editor build's; no errors; 86 minutes.

## Correction (milestone 426)

This milestone's builds kept the approximate curves in two shaders: the post-processing and the light resolve. Their
generated headers did not depend on `tonemap_inc.glsl` in the parent folder (decision 0584). Built correctly:
* `shadowed_street` 1.06 → 0.18 (0.77 measured above), `ies_lights` 0.57 → 0.26, `many_lights` 0.22 → 0.09;
* `materials` goes further, 1.25 → 1.52: its post-processing's approximate decoding had brightened it, which milestone
  426's glow makes up for;
* 11 base scenes come closer and 1 goes further.

Four goldens of `compatibility_exact_srgb` are blessed again.

## Next

* **GI on Compatibility**, the widest gap left (17-37 levels).
* `spot_shadows` (3.1): where the two renderers' shadow maps put a texel.
* FellowGasVolume3D (fire and smoke) on Compatibility: drawn only on Forward+ and Mobile (`fire` 2.05).

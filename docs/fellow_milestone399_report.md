# FellowEngine — milestone 399 report (light projectors on Compatibility)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0556. The cloud container; no GPU.

## What

FellowEngine draws IES profiles and light functions through a light's projector. The RenderingDevice renderers keep
projectors in their decal atlas. Stock's Compatibility renderer has none and draws no projector: on the web an IES
downlight is a bare omni light, and a light function is ignored.

`rendering/fellow/lights/compatibility_projectors` (off) changes that:
* **The array.** Each projector texture is copied into a layer of a texture array: when the set changes, and for each
  view for ViewportTextures and AnimatedTextures (decision 0471's `decal_atlas/dynamic_textures`).
* **The reads.** The scene shader's omni and spot light functions read the array:
  * an omni light its panorama by direction;
  * a spot light its picture through its frustum, as the other renderers do.
* **The unit.** A lit material reads it where its draw leaves a texture unit, as the weather's samplers do.

## Checks

Compatibility (llvmpipe) with milestones 395's and 398's options, against Forward+ (lavapipe), levels mean:

| scene | without | with |
|---|---:|---:|
| `ies_lights` | 83.1 | 18.9 |
| `light_function` | 28.9 | **1.4** |
| `ies_fog` | 34.3 | 8.7 |
| `ies_gi` | 64.1 | 18.9 |

* **Each light of `ies_lights` alone** is within 1.2 levels of Forward+. All four with their shadows off are within
  0.32.
* **What is left in `ies_lights`** is the second shadowed light's pass, which Compatibility still blends in sRGB.
* **What is left in `ies_fog` and `ies_gi`** is their fog and GI, which Compatibility does not draw.
* **`light_function`.** The SubViewport's caustics and the AnimatedTexture's later frame are drawn. The decal is not:
  Compatibility has no decals.
* **The whole suite:** 143 scenes (`compatibility_projectors` and `compatibility_projectors_units` new, four pictures),
  140 identical, `gi_cover` 1 level off in 0.08 % of its pixels (its known variation), the new units group's pictures
  identical to `compatibility_projectors`' (their goldens blessed from them), no errors; every other Compatibility group
  unchanged (the option off: stock's frame); 28 minutes.

## Next

* **Every light summed in linear light.** The rest of `ies_lights`, `soft_lights` and `lights`: decision 0552 for every
  additive pass, not only the first.
* **The cost on a phone and in a browser.** One pass per projector into the array when it changes, and one array read
  per lit fragment and light with a projector.

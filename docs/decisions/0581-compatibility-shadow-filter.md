# 0581 — Forward+'s shadow filter and biases on the Compatibility renderer

Status: **KEEP** (`shadows/compatibility_shadow_filter`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`: the defines, each light's filter width and biases;
* `drivers/gles3/shaders/scene.glsl`: the filter, a directional light's biases where its map is read;
* `drivers/gles3/shaders/effects/fellow_volumetric_fog.glsl`: the directional shadow data's stride;
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_shadow_filter` group.

## Problem

Forward+ and Mobile filter a shadow without a light size (`scene_forward_lights_inc.glsl`):
* a Vogel disk of the soft shadow quality's sample count (4 at Soft Low), rotated per pixel by a hash;
* as wide as the quality's radius (2 texels at Soft Low) times the light's `shadow_blur`;
* for a directional light, narrower in farther splits unless they blend.

They also apply a directional light's biases where its map is read:
* the depth bias along the light, widened by the same radius and blur;
* the normal bias without its part along the light.

A spot light's depth bias widens the same way. The Compatibility renderer differs in four ways:
* It takes 1, 5 or 13 taps in a fixed cross, 1 texel apart (5 at Soft Low and Medium).
* It does not filter an omni light's shadow.
* It draws a directional light's map with a depth bias that shrinks with the distance from the map's camera.
* It offsets the receiver along its whole normal.

With every Compatibility option, the base scenes with shadows differed from Forward+ in two ways:
* Their edges were harder and evenly stepped where Forward+'s are dithered.
* Grass and other surfaces at a slant to the sun shadowed themselves where Forward+'s do not.

The largest gaps: `meadow` 4.15 levels from Forward+, `spot_shadows` 4.64, `hair` 2.33.

## Change

`rendering/fellow/shadows/compatibility_shadow_filter` (off, read at start-up). Compatibility samples a shadow as the
other renderers do.

* **The filter.** The quality's sample count (directional and positional each) on a Vogel disk, rotated per pixel by
  the same hash. It is as wide as the quality's radius times the light's blur, in the map's texels.
  * A spot light's disk lies in its map.
  * An omni light's disk lies in the plane across the direction to the pixel, 2 texels of its cube face per radius.
  * A directional light's farther splits narrow by the first split's distance over theirs unless they blend.
  * Hard takes one tap in the middle.
* **A directional light's biases**, as Forward+'s `BIAS_FUNC`:
  * The map is drawn without a depth bias.
  * The receiver moves along the light by the bias / 100 × the split's bias scale × the blur × the radius.
  * The receiver moves along its normal by the normal bias, less its part along the light.
* **A spot light's depth bias.** With `compatibility_spot_bias` (decision 0572), the bias added where the map is read
  is multiplied by the filter's width. Without it, stock's bias in the map is multiplied by the same width.

Lights with a size keep decision 0580's soft shadows; their bias widens by the blur alone, as on Forward+. The data:
* the positional shadows' padding holds the filter width;
* the directional shadow data gains two vectors: the filter width and whether the splits blend, and each split's bias.

The volumetric fog's copy of the directional data gains them too, to keep its array's stride.

Not done:
* directional lights' angular distance (PCSS). It was tried on `wip/m423-dirpcss` and set aside. A new sun-lit test
  scene went from 2.28 to 4.92 levels from Forward+: the ground shadowed itself through the blocker search. Forward+'s
  is only about 2 levels darker there.
* Forward+'s frame count in the rotation. It turns the noise every frame for TAA, and it is 0 without TAA.

## Measurements

The 58 base scenes, every Compatibility option (decision 0580's included), against Forward+'s goldens (lavapipe):

| scene | without | **with** | pixels over 16 |
|---|---:|---:|---|
| `meadow` | 4.15 | **1.39** | 15 716 → 6 320 |
| `spot_shadows` | 4.64 | **3.13** | 11 919 → 7 817 |
| `hair` | 2.33 | **1.19** | 4 631 → 1 148 |
| `hair_strands` | 2.81 | **1.78** | 6 221 → 3 280 |
| `geometry`, `instances` | 1.84 | **0.77** | 4 478 → 840 |
| `impostors` | 0.69 | **0.49** | 1 070 → 378 |
| `materials` | 1.15 | 1.25 | 2 337 → 2 345 |
| average | 2.72 | **2.55** | |
| average without the 4 GI scenes | 1.17 | **1.00** | |

* 28 scenes come closer and 2 go further: `materials` by 0.10, `weather_gi` by 0.01.
* 32 scenes are within 1 level (30 before) and 48 within 2 (45 before).
* No errors.

**The biases matter as much as the filter.** The filter alone, with stock's biases, gave these:
* `meadow` 3.51;
* `spot_shadows` 3.34;
* `weathering` 2.44 → 2.56: its ground speckled where the rotated taps reached past stock's small bias.

Forward+'s biases gave `meadow` 1.39 and `weathering` 2.44.

**Why `materials` goes further.** Its ground now darkens by a fraction of a level under the sun, as on Forward+:
* Forward+'s ground with the shadow is 0.17 levels below its ground without it.
* Compatibility's is now 0.13-0.34 below; before it was not darkened at all.

Compatibility's ground was already 0.4-0.6 levels darker than Forward+'s for other reasons.

The rest of `spot_shadows` has two sources:
* The noise falls on different pixels where the maps' texels differ.
* The fence's top edge is a texel off.

At Hard (positional) with Ultra (directional) and the reverse, `lights`, `soft_lights` and `shadows` draw without
errors.

No GPU here, so the cost is counted, not measured:
* At Soft Low, 4 taps where stock takes 5, plus a hash and a rotation per pixel.
* At Soft High and Ultra, 16 or 32 where stock takes 13.
* A few more instructions per vertex for a directional light's biases.

The suite: 242 of 243 scenes (7 new: the `compatibility_shadow_filter` group) identical to their goldens and `gi_cover`
1 level off in 2.3 % of its pixels (SDFGI's known variation; the release template's 1 level from the editor build's in
2.4 %); every other picture unchanged; the release template's other pictures identical to the editor build's; no errors;
87 minutes.

## Decision

KEEP, off as the other Compatibility options.

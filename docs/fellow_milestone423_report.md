# FellowEngine — milestone 423 report (Forward+'s shadow filter and biases on Compatibility)

Status: **FINAL** (2026-12-14). Branch `fellow/geometry`. Decision 0581. The cloud container; no GPU.

## What

After milestone 422 the scenes furthest from Forward+ on Compatibility, GI aside, were mostly scenes with shadows:
* `meadow` 4.15 levels;
* `spot_shadows` 4.64;
* `hair` 2.33.

Forward+ filters a shadow over a rotated Vogel disk, whose noise looks dithered. Compatibility took 1, 5 or 13 taps in
a fixed cross, so its edges were hard and evenly stepped. It did not filter an omni light's shadow at all. Its sun's
biases also differed: the depth bias was drawn into the map and shrank with distance. The grass, the hair cards and
the cascades' far objects shadowed themselves where Forward+'s do not.

**The change (decision 0581).** `rendering/fellow/shadows/compatibility_shadow_filter` (off, start-up).

The filter, as Forward+'s:
* a Vogel disk of the soft shadow quality's sample count, rotated per pixel by the same hash;
* as wide as the quality's radius times the light's shadow blur;
* in a spot light's map, across the direction to the pixel for an omni light's cube map, and narrower in a directional
  light's farther splits unless they blend.

The biases, as Forward+'s:
* A directional light's depth bias is added where the map is read, along the light, and widened with the filter.
* Its normal bias loses its part along the light.
* A spot light's depth bias widens with the filter too.

Lights with a size keep milestone 422's soft shadows.

## Measurements

The 58 base scenes, every Compatibility option, against Forward+'s goldens:

| scene | without | **with** |
|---|---:|---:|
| `meadow` | 4.15 | **1.39** |
| `spot_shadows` | 4.64 | **3.13** |
| `hair` | 2.33 | **1.19** |
| `hair_strands` | 2.81 | **1.78** |
| `geometry` | 1.84 | **0.77** |
| `materials` | 1.15 | 1.25 |
| average (without GI) | 2.72 (1.17) | **2.55 (1.00)** |

* 28 scenes come closer and 2 go further.
* `materials`' ground now darkens by a fraction of a level under the sun, as Forward+'s does. It was already darker
  than Forward+'s for other reasons.
* The filter alone, without Forward+'s biases, did half as much: `meadow` reached 3.51, and `weathering`'s ground
  speckled.
* Hard and Ultra qualities draw without errors.

**Set aside:** directional lights' angular distance (PCSS, branch `wip/m423-dirpcss`). On a new sun-lit scene it went
from 2.28 to 4.92 levels from Forward+: the blocker search found the ground itself.

**Cost:** not measured, no GPU. At Soft Low it takes 4 taps where stock takes 5, plus a hash and a rotation per pixel.

**The suite:** 242 of 243 scenes (7 new: the `compatibility_shadow_filter` group) identical to their goldens and
`gi_cover` 1 level off in 2.3 % of its pixels (SDFGI's known variation; the release template's 1 level from the editor
build's in 2.4 %); every other picture unchanged; the release template's other pictures identical to the editor build's;
no errors; 87 minutes.

## Next

* **GI on Compatibility**, the widest gap left (17-37 levels).
* `spot_shadows`' remaining 3.1 levels: where the two renderers' shadow maps put a texel.
* `blades` (3.5) and `hair_strands` (1.8): FellowEngine's own geometry on Compatibility.

# FellowEngine — milestone 382 report (hair strands on Mobile)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0539. The cloud container; no GPU.

## What

* **The gap.** `FellowHair3D`'s strand mode draws each hair as a line of its true width, through a compute rasterizer.
  It was Forward+ only: the rasterizer's last step writes the colour buffer as a storage image, which Mobile's colour
  attachment is not. On Mobile the node fell back to its ribbons.
* **The last step as a raster pass.** The rasterizer's depth pass (decision 0420) already reads its accumulation
  buffer in a fragment shader. A second mode of that shader now computes the composite there: the strands' alpha and
  averaged light. It is blended over Mobile's colour attachment (`FellowRasterBlend`), with the light divided by
  Mobile's luminance multiplier. The rest of the rasterizer is compute work on buffers of its own, so it runs on Mobile
  unchanged. The depth is written as on Forward+.
* **Mobile's frame.** The strands' frame begins once the lights' buffers are filled, before Mobile decides whether to
  merge its opaque and transparent passes; a frame without strands in view keeps them merged. The strands are drawn
  between the passes, in Forward+'s order (after the rainbow, before the gas).
* **Not done: the terrain's grass blades** (decision 0422) stay Forward+'s. Within their range they hide the grass
  meshes through a MultiMesh's per-instance ranges (decision 0122). Only Forward+'s instance culling applies those
  ranges, so on Mobile the meshes stood over the blades. That was tried with the terrain check
  (`bench/terrain_check.gd --foliage=1 --grass_strands=20`) and the terrain's change reverted.

## Checks

* **The suite's `hair_strands` scene against Forward+'s golden** (lavapipe, Mobile in full precision):

  | Mobile | mean difference (levels) | pixels more than 16 levels off |
  |---|---|---|
  | before (the ribbons) | 1.386 | 2 525 |
  | after (the strands) | 0.716 | 0 |

  The hair looks as on Forward+; it was looked at.
* **`mobile/hair_strands`** is a new golden. Forward+'s is exact.
* **The whole suite passes** (90 scenes, 32.5 min; `base/gi_cover` 1 level off in 0.08 % of its pixels, its known
  flake, within its tolerance).

## Next

* MultiMesh per-instance ranges on Mobile (decision 0122). They would bring the terrain's grass blades there too, and
  the terrain foliage's own range ends and fades.
* On a phone: the strands' cost.

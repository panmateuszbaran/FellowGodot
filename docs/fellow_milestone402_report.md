# FellowEngine — milestone 402 report (every light in linear light on Compatibility)

Status: **FINAL** (2026-12-11). Branch `fellow/geometry`. Decision 0559. The cloud container; no GPU.

## What

Compatibility draws an opaque draw's further shadowed lights in passes of their own. Each pass is encoded to sRGB and
added to the picture, and two overlapping shadowed lights wash it out. Milestone 395 summed only the first in linear
light.

`rendering/fellow/lights/compatibility_linear_sum_all` (off) sums every light in linear light:
* **The accumulation.** A frame with such passes renders the opaque pass into a half-float second attachment too. The
  base passes write their light before tone mapping; the further passes add theirs.
* **The resolve.** One full-screen pass tone maps and encodes the sum once where they did.

## Checks

| scene | before | now |
|---|---:|---:|
| `ies_lights` | 18.9 | **0.34** |
| `soft_lights` | 38.5 | **1.6** |
| `pos_cache` | 7.9 | **0.7** |
| `lights` | 8.4 | 5.3 |

Levels mean from Forward+, with milestones 395, 398 and (for `ies_lights`) 399 on.

* **The other 44 base scenes are unchanged.**
* **The whole suite:** 153 scenes (`compatibility_all`'s six new), 152 identical, `gi_cover` 1 level off in 0.08 % of
  its pixels (its known variation), no errors; `compatibility_linear` and every other Compatibility group unchanged (the
  option off, or no further light pass: stock's frame); 28 minutes.

## Compatibility after milestones 386-402

Every base scene on Compatibility with all six options on, against Forward+ (levels mean):

| how far | milestone 397's survey | milestone 398's | now |
|---|---:|---:|---:|
| under 2 | 2 | 2 | **7** |
| under 8 | 24 | 29 | **35** |
| under 12 | 29 | 34 | **40** |

What remains far is what the renderer does not draw: GI, volumetric fog, the FFT water's waves, and the rain's and
ripples' sky reflections.

## Next

* **Defaults (the owner's call).** Whether the six Compatibility options (`linear_sum`, `default_material`,
  `projectors`, `area_textures`, `light_function`, `linear_sum_all`) should be on by default.
* **Cost.** What they cost on a phone and in a browser.
* **The water's waves on Compatibility**: the FFT spectrum as fragment passes.

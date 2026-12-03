# FellowEngine — milestone 307 report (a sized light's terminator no longer cut)

Status: **FINAL** (2026-12-03). Branch `fellow/geometry`. Decision 0458. In the cloud only (lavapipe; the GPU not in use).

* **Found while reading the omni light's shading for the next step:** FellowEngine's backfacing skip returns from a
  positional light where stock's N·L (with its size term A) is 0. Decision 0456's sphere diffuse reaches further, to
  N·L = −sin θ, so the skip cut its spline off: a hard terminator on round surfaces under every sized omni and spot
  light (the osteria's chandelier among them), where the light still gave 0.03-0.06 of its full strength.
* **Fixed** (decision 0458): the skip takes the light's reach below the horizon as the shading does (sin θ with the
  sphere's diffuse, A without). The picture is now the same as with the skip off; against 512 points through the
  light's ball the largest error 50 → 21 levels with the light near (the mean 0.68 → 0.57), 18 → 9 with it far.

## Checks

* Lavapipe: decision 0456's spheres and floor, the light far (radius 0.4 m) and near (0.6 m): point, stock, 0456 before
  and after the fix, the fix with the skip off, the reference; the terminators looked at side by side.
* The image regression suite with the release template: 56 scenes, all as their goldens but `soft_lights` (`gi_cover`
  within its known one level): 0.3 % of its pixels brighter by up to 21 levels, the big ball's terminator and a box's
  face turned just away from the light — blessed in `base` and `sun_disk` after a look; `sphere_off` still matches
  `stock_soft` exactly; the release template as the editor build.

## Next

1. Job m306a on the RTX when the GPU may be used (it now takes this fix too).
2. From milestone 293's list: local lights' shadows the virtual way.

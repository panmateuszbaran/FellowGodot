# FellowEngine — milestone 381 report (the smoke's shadow on Mobile)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0538. The cloud container; no GPU.

## What

* **The gap.** A gas volume's smoke shades the sun on the surfaces under it on Forward+, which marches each pixel of its
  depth pre-pass towards the sun. The Mobile renderer has no depth pre-pass, so since milestone 375 it drew the smoke
  without its shadow.
* **A map of the smoke seen from the sun.** `FellowGas::process_sun_map()` covers the shadow-casting volumes with a
  plane facing the sun, 256 × 256 texels. For each texel it follows the light's way down through the volumes and keeps
  four values: where their stretch starts and ends, and the smoke's optical depth halfway down it and at its end. It
  reads the same light textures as Forward+'s pass.
* **Mobile's scene shader** multiplies the first directional light by the map: no shadow above the stretch, all of it
  below (the ground under a fire), interpolated inside (a body in the smoke). It runs under the clouds' shadow's
  specialization bit, since Mobile has no free bit left. The map's frame rides in the weather's block.
* **Mobile's gas frame now begins before its opaque pass**, as on Forward+, so that the map is there when the pass
  reads it.

## Checks

* **The suite's fire scene against Forward+'s golden** (lavapipe, Mobile in full precision):

  | | mean difference (levels) | pixels more than 16 levels off |
  |---|---|---|
  | Mobile before | 0.793 | 428 |
  | Mobile after | 0.717 | 0 |

  The plume's shadow now lies on the ground beside the fire, as on Forward+; it was looked at.
* **Two pillars added** (a scratch copy of the scene): one standing in the smoke, one in the plume's shadow on the
  ground. Mobile against Forward+: 0.741 levels mean, 28 pixels over 16, all of them the flame's edge against the
  pillar in the smoke (the half-resolution trace's upsampling), none in the shadows.
* **`mobile/fire` re-blessed.** Forward+'s goldens and Mobile's others are exact.
* **The whole suite passes** (89 scenes, 36.5 min, every picture exact).

## Next

The map's cost needs a GPU: one compute pass of 65 536 threads per frame while smoke casts a shadow.

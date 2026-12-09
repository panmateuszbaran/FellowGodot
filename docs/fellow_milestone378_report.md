# FellowEngine — milestone 378 report (the sky atmosphere, the volumetric clouds and their shadows on Mobile)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0535. The cloud container; no GPU.

## What

With FellowEngine's sky settings on (`post/atmosphere/enabled`, `post/clouds/enabled`), the Mobile renderer drew a
plain procedural sky under a white sun. It now draws, as Forward+ does:
* the volumetric clouds and the shadows they cast;
* the atmosphere's warm sunlight;
* its haze over distant surfaces.

* **Shared passes.** Three of them moved from Forward+ into the shared renderer:
  * the atmosphere's update: the tables a sky shader reads, the camera's height and the sun's tint;
  * the clouds' pass;
  * the clouds' shadow pass.

  Each renderer passes its own projection.
* **Shared shader arithmetic.** The aerial perspective and the clouds' composite moved into includes. Forward+'s
  compute passes call them unchanged.
* **Raster entries for Mobile.** Two raster shaders draw them into Mobile's colour attachment, blended as colour ×
  transmittance + light. `FellowRasterBlend` is a small helper for these blended full-screen draws.
* **Mobile's frame.** Mobile updates the atmosphere before its sky. It writes the clouds' shadow into the weather
  block before its first draw. Between the opaque and transparent passes it draws the aerial perspective, the clouds,
  the rainbow and the gas, in Forward+'s order.
* **Mobile's scene shader.** Under a new specialization bit it multiplies the sun's shadow by the clouds' map, and
  greys the sky's light and reflections where the clouds cover it.

## Checks

* **The suite's sky scene with the post settings, against Forward+'s golden** (lavapipe, Mobile in full precision):

  | | mean difference (levels) | pixels more than 16 levels off |
  |---|---|---|
  | before | 19.89 | 85 218 |
  | atmosphere and clouds | 7.68 | 24 729 |
  | their shadows too | 6.60 | 20 019 |

  The rest is mostly Forward+'s bloom, light shafts and local exposure. The shared post process runs them only where the
  colour buffer can be a storage image, although they only read it (next).
* **`mobile_post/sky`** (Mobile with the post group's settings) is a new group and golden, and was looked at.
* **Forward+'s post golden is exact.** Moving the passes and the shader arithmetic changed nothing there.
* **The whole suite passes** (85 scenes, 22.6 min).

## Note

The container restarted during the first suite run. The clouds' shadow (planned as milestone 379) was already
written by then, so it is part of this milestone and the suite ran on both together.

## Next

On a phone: what a frame with clouds costs on Mobile. The pass split (decision 0532) and the trace's cost both need
measuring there.

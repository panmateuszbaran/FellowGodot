# FellowEngine — milestone 394 report (the snow's tracks on Compatibility)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0551. The cloud container; no GPU.

## What

Since milestone 391, snow lies on Compatibility, the renderer of the web and older phones, but without footprints. On
Forward+ and Mobile a compute kernel presses trackers' and `stamp()`'s capsules into a world-anchored texture that wraps
around the camera. The tracks have rims, are pressed only where a tracker touches the ground, fill back as snow falls,
and are forgotten as the camera moves on.

The kernel is now a full-screen pass, as the trampling's was in milestone 368:
* **The texture.** The R16F texture is ping-ponged between two. Every texel finds the cell it holds, starts as fresh
  snow when the window has moved past it, fills back, then takes the stamps.
* **The stamps** go in batches of 64. The trackers' contact test reads the rain's heightfield.
* **The work** travels from the rain node through `FellowCompatibilityWind`: the window, the refill and the stamps,
  the same bytes its kernel gets.
* **Reading it.** Wet materials read the texture on milestone 390's fifth unit from the top.

The warnings about tracks on Compatibility are gone. Without float colour targets the snow lies without tracks.

## Checks

| deep snow, a walked tracker and a stamped groove (`snow_tracks`, new) | |
|---|---:|
| pixels the tracks change, Forward+ | 3 606 |
| of those, changed on Compatibility too | **3 579** (99 %) |
| correlation of the two track effects | **0.998** |

* The scene is lit dimly by a colour ambient. Compatibility's brighter lighting (stock's difference) clipped the
  snow to white under the sky's light, which would have hidden the tracks' shading.
* With 16 texture units it is drawn as with the driver's units.
* The whole suite: 122 scenes (`base/snow_tracks`, `compatibility/snow_tracks` and `compatibility_units/snow_tracks`
  new), 121 identical, `base/gi_cover` 1 level off in 2.2 % of its pixels, within its tolerance of 1 level; the twelve
  scenes of `compatibility_units` equal to `compatibility`'s; 29 minutes.
* The cost is not measured (no GPU). The pass covers the whole window, 2048 x 2048 by default, each frame a tracker
  walks, where
  the kernel covers the stamps' bounds.

## Next

* Compatibility's brighter lighting: why a plain scene draws about 45 % brighter there than on Forward+.

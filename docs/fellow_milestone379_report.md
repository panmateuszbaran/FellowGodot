# FellowEngine — milestone 379 report (bloom, light shafts, local exposure and the lens effects on Mobile)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0536. The cloud container; no GPU.

## What

FellowEngine's post settings now look the same on the Mobile renderer as on Forward+:
* the bloom, its lens flare and lens dirt;
* the light shafts;
* the local exposure;
* the white balance;
* the chromatic aberration, vignette and film grain.

Before, Mobile ignored them without a word.

* **Why they were missing.** Decision 0535 blamed the shared post process, which ran these effects only where the
  colour buffer can be a storage image. Removing that condition changed nothing: the picture stayed identical. The
  real cause was the tone mapper. Mobile tone maps with its own shader, `tonemap_mobile.glsl`, and none of
  FellowEngine's additions to `tonemap.glsl` were ever put into it.
* **Mobile's tone mapper.** It now has `tonemap.glsl`'s code for these effects, in the same order. Each sits behind a
  specialization constant (18-23), so a frame without them runs stock's code. Their textures and uniform buffer are on
  set 0 with the rest (Mobile keeps one set for Mali). The lens values use the push constants' padding.
* **The passes.** The local exposure's grid, the bloom, the flare and the shafts are compute passes that only read the
  colour buffer, so they now run on Mobile too. The flare's and shafts' thresholds are divided by Mobile's luminance
  multiplier, so that they cut at the same light.
* **The subpass.** Mobile usually tone maps in a subpass of its scene pass. The vignette and film grain work there. The
  bloom, shafts, flare, local exposure, chromatic aberration and white balance take Mobile out of it. With MSAA, Mobile
  resolves its depth for the light shafts.

## Checks

* **The suite's sky scene, Mobile against Forward+** (lavapipe, Mobile in full precision, levels are the mean over the
  channels):

  | settings | before | after | pixels more than 16 levels off |
  |---|---|---|---|
  | the post group's | 6.62 | 0.92 | 22 670 → 0 |
  | plus chromatic aberration, white balance 4500 K, lens flare | — | 0.88 | 0 |
  | the post group's with MSAA 2x | — | 0.92 | 0 |
  | a vignette alone (Mobile's subpass) | — | 0.92 | 0 |

  The 0.92 left is the renderers' own difference in the plain scene: the same with nothing on but a vignette. Film
  grain adds 3.2 levels to both renderers alike. The pictures were looked at.
* **`mobile_post/sky` re-blessed.** `mobile_lens/sky` is new: Mobile's subpass with the vignette and grain.
* **Forward+'s goldens are exact.** The shared uniform-buffer code and the thresholds (divided by 1 there) change
  nothing.
* **The whole suite passes** (86 scenes, 23.7 min; `base/gi_cover` 1 level off in 0.08 % of its pixels, its known
  flake, within its tolerance).

## Next

On a phone: what these effects cost Mobile. Most of them take it out of its post-processing subpass, which adds a
full-screen pass and a round trip of the colour buffer through memory. The compute passes cost what they do on
Forward+.

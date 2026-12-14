# FellowEngine — milestone 426 report (Forward+'s glow on Compatibility)

Status: **FINAL** (2026-12-14). Branch `fellow/geometry`. Decision 0584. The cloud container; no GPU.

## What

Forward+ makes the environment's glow in levels. Level 0 is at half the scene's size, and each level is a 9-tap
Gaussian of the one above. The first is made from the scene in linear light, past the HDR threshold. The tone mapper sums
the levels the environment weighs and blends them with its blend mode. The Compatibility renderer blurs its
sRGB-encoded picture once with a dual filter, whatever the levels, and screens it in. `materials`' green emissive ball
wears a wide halo on Forward+ and almost none on Compatibility.

**The change (decision 0584).** `rendering/fellow/post/compatibility_glow` (off, start-up) makes Forward+'s glow there:
* **The levels.** The mip levels of a half-float texture, each made in two passes, across and down. Level 0 decodes
  the scene's texels to linear light before filtering them, weighs fireflies down, and keeps what passes the threshold
  or the bloom, capped.
* **The blending.** In the post-processing pass the weighed levels are summed, bicubic or bilinear by the project's
  upscale mode, and the glow map applied. They are blended in linear light with the environment's blend mode: add,
  screen, replace or mix before the tone mapping, soft light after it.

Stock's glow stays without float colour targets or with several views.

**A build fix and a correction.** The effect shaders include the parent folder's `tonemap_inc.glsl`, and their
generated headers did not depend on it. Milestone 425's builds therefore kept the approximate sRGB curves in the
post-processing and the light resolve. The headers depend on it now. Measured again, milestone 425's exact curves do
more than reported: `shadowed_street` 1.06 → 0.18, where 0.77 was reported. They also move one scene further:
`materials` 1.25 → 1.52. Its post-processing's approximate decoding had brightened it, which this milestone's glow makes
up for. Four goldens of that group are blessed again. On stock Compatibility alone the
figures stand: 11 of 17 scenes closer, 4 further by 0.46 at most.

## Measurements

Every Compatibility option, against Forward+'s goldens:

| scene | stock's glow | **Forward+'s** |
|---|---:|---:|
| `materials` (screen) | 1.52 | **1.22** |
| `background_color` (screen) | 0.48 | **0.41** |
| `glow_levels` (soft light, levels 1, 2, 4 and 6, a glow map) | 2.08 | **0.81** |

The base scenes without glow are unchanged.

**Cost:** not measured, no GPU. Two 9-tap passes per level, 36 texel fetches per pixel for the first at half size, up
to 7 levels read in the post-processing.

**The suite:** 263 of 264 scenes (4 new: the `compatibility_glow` group and `glow_levels` in the base group; 4 goldens
of `compatibility_exact_srgb` blessed again) identical to their goldens and `gi_cover` 1 level off in 0.08 % of its
pixels (SDFGI's known variation); every other picture unchanged; the release template's pictures identical to the editor
build's; no errors; 86 minutes.

## Next

* **Grass blades on Compatibility** (`blades`, 3.5 levels: boxes stand in for them).
* **GI on Compatibility**, the widest gap left (17-37 levels).
* `screen_light` (2.0): an area light's textured light is bluer on Forward+.

# FellowEngine — milestone 437 report (area light textures on Mobile as on Forward+)

Status: **FINAL** (2026-12-15). Branch `fellow/geometry`. Decision 0595. The cloud container; no GPU.

## What

After milestone 436, Mobile's largest gap from Forward+ outside the GI scenes was `screen_light`, at 5.28 levels. In
that scene a SubViewport's picture lights a dark room through an AreaLight3D. On Mobile its colours reached the walls
too sharply and too saturated.

An area light's texture is read from blurred mip levels, blurrier the further a surface is from the light. Forward+
blurs each level with a compute pass. Mobile uses a 13-tap raster downsample about a third as wide, so its levels stay
sharp.

**The change (decision 0595):** `rendering/fellow/post/mobile_gaussian_mips`, off by default.
* Mobile's raster blur uses Forward+'s compute kernel in one pass: 7 × 7 taps, the same weights, summing order and
  edge clamp.
* Every raster mip chain gets it: AreaLight3D's atlas, its bake, and the screen texture's mip levels.

## Measurements

Mobile with its fog, clusters and float buffers on, levels from Forward+:

| scene | before | **after** |
|---|---:|---:|
| `screen_light` | 5.28 | **0.00** |

`screen_light` on Mobile is now pixel for pixel Forward+'s picture.

The other 60 base scenes are identical with and without the option. Mobile's mean without the GI scenes went from
0.58 to **0.48**, below Compatibility's 0.56. 51 of 61 scenes are within 1 level, 55 within 2.

**Cost:** not measured, no GPU. Each pixel of each smaller level reads 49 taps instead of 13, whenever the chain is
made: once for a still texture, every frame for a ViewportTexture.

**The suite:** 305 of 306 scenes (1 new: the `mobile_gaussian_mips` group) identical to their goldens and `gi_cover` 1
level off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the Mobile groups included;
the release template's pictures identical to the editor build's; no errors. In two runs: the first reached its time
limit after 284 scenes, slowed by the next milestone's build beside it; the other 22 ran alone (5 minutes); the captures
of both compared as the suite compares them.

## Next

Milestone 438: Forward+'s environment BRDF on Mobile. Forward+ reads its DFG table and adds multiscatter energy
compensation. Mobile uses Lazarov's analytic fit, which is brighter at grazing angles. `glossy_horizon` (2.97) is 17
levels brighter just below the horizon.

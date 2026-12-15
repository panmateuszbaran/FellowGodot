# FellowEngine — milestone 431 report (FellowHair3D's strands on Compatibility)

Status: **FINAL** (2026-12-15). Branch `fellow/geometry`. Decision 0589. The cloud container; no GPU.

## What

`FellowHair3D`'s Render Mode Strands draws the hair with FellowEngine's compute strand rasterizer: smooth, dense hair
built up from each strand's true coverage. Compatibility has no compute shaders, so it drew the node's ribbons. The
ribbons dither their coverage for TAA, which Compatibility does not have, so the hair was sparse and grainy: 1.26
levels from Forward+ with every Compatibility option.

The ribbons were also narrower than meant. Their pixel size divides by the projection's y scale, which is negative when
the picture is drawn flipped, and Compatibility always draws it flipped. The ribbons came out under a pixel wide.

**The change (decision 0589).** With Render Mode Strands on Compatibility, the ribbons use a blended variant of their
shader:
* the pixel size uses the absolute value of the y scale;
* each ribbon is drawn a few pixels wide, and each pixel gets the strand's coverage as the rasterizer computes it
  (milestone 429's blades use the same);
* the pixels are blended over the scene, in linear light with milestone 430's option.

No option is needed: the node's mode asks for it, and its Compatibility warning is gone. The ribbons mode is unchanged
on every renderer.

## Measurements

| `hair_strands`, levels from Forward+ | before | **after** |
|---|---:|---:|
| every Compatibility option | 1.26 | **0.60** |
| with `compatibility_linear_blending` too | 1.26 | **0.42** |
| stock Compatibility | 10.55 | **9.82** |

The hair is smooth and dense where Forward+'s is. `hair` (the ribbons mode) and Forward+'s pictures are unchanged.

**Left as it is:** the ribbons mode keeps its pixel size. Fixing it there too would widen Forward+'s ribbons, changing 3 %
of `hair`'s pixels with more dither, which only TAA resolves. That needs a check with TAA.

**Cost:** not measured, no GPU. The ribbons are a few pixels wide and blended: a few times the fragments.

**The suite:** 280 of 281 scenes (2 new: `hair_strands` in the `compatibility` and `compatibility_linear_blending`
groups) identical to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every
other picture unchanged, `hair` (the ribbons mode) on every renderer included; the release template's pictures identical
to the editor build's; no errors; 87 minutes.

## Next

* **The ribbons mode's pixel size** where the picture is flipped, checked with TAA.
* **The wind on Compatibility's grass blades.**
* **FellowGasVolume3D on Compatibility** (`fire`, 1.9).

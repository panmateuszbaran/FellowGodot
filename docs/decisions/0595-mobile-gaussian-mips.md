# 0595 — the Mobile renderer's raster mip chains with Forward+'s gaussian kernel

Status: **KEEP** (`post/mobile_gaussian_mips`, off, start-up) · Branch `fellow/geometry` · Code:
* `servers/rendering/renderer_rd/effects/copy_effects.{h,cpp}`: a raster blur mode, `BLUR_MODE_FELLOW_GAUSSIAN_COPY`,
  compiled only with the option and used by `gaussian_blur_raster()`;
* `servers/rendering/renderer_rd/shaders/effects/blur_raster.glsl`: its kernel (`MODE_FELLOW_GAUSSIAN_COPY`);
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `mobile_gaussian_mips` group.

## Problem

After milestone 436 the largest gap between Mobile and Forward+ outside the GI scenes was `screen_light`, at 5.28
levels. In that scene a SubViewport's picture lights a dark room through an AreaLight3D. On Mobile the walls and the
floor took the picture's colours too sharply and too saturated: red and purple edges on the wall, a blue floor. On
Forward+ the same light is a soft grey-green.

An area light's texture is read from an atlas with blurred mip levels. A surface takes a blurrier level the further it
is from the light. Each level is made from the one before with a gaussian blur:
* **Forward+** uses the compute version (`copy.glsl`, `MODE_GAUSSIAN_BLUR`). It reads 7 × 7 taps at the smaller level's
  pixel centres, with separable weights about 1.6 of its pixels wide.
* **Mobile** cannot use compute there, so it uses the raster version (`blur_raster.glsl`, `MODE_GAUSSIAN_BLUR`). That is
  a 13-tap downsample reaching one pixel out, about 0.6 pixels wide.

Each level of Mobile's chain is about a third as blurred as Forward+'s, and the difference compounds down the chain.
The same raster blur makes the screen texture's mip levels on Mobile, which shaders read with `textureLod()`.

## Change

`rendering/fellow/post/mobile_gaussian_mips` (off, read at start-up). With it, `CopyEffects::gaussian_blur_raster()`
draws a new raster mode in place of the 13-tap downsample. The mode is the compute version's kernel in one pass:
* **The taps.** 7 × 7 taps at the destination's pixel centres, sampled bilinearly from the larger level.
* **The sums.** The compute version's weights, summed in its order: each row first, then the rows.
* **The edges.** The compute version's clamp of a tap to the destination. That clamp keeps a tap's parity, because it
  loads pairs of pixels.

The destination's size and the region's origin travel in two unused push-constant fields. The mode is compiled only
when the option is on. Every user of the raster blur gets it:
* AreaLight3D's atlas, each frame for a ViewportTexture;
* the atlas `bake_render_area_light_atlas()` makes;
* the render target's back-buffer mip levels.

Off, the variant is disabled and the blur is stock's.

## Measurements

Every base scene on Mobile (lavapipe, full precision, its volumetric fog, light clusters and float buffers on) against
Forward+'s goldens, levels mean (pixels more than 16 levels off):

| scene | before | with this option |
|---|---:|---:|
| `screen_light` | 5.281 (34 688) | **0.000** (0) |

* **The other 60 base scenes are identical** with and without the option: none has an area light with a texture.
* **Mobile's mean without the GI scenes** goes from 0.575 to **0.482**, below Compatibility's (0.56). 51 of the 61
  scenes are within 1 level and 55 within 2.

`screen_light` on Mobile is now Forward+'s picture pixel for pixel. The area light's shading is the same code in both
renderers, so its atlas was the only difference.

No GPU here, so the cost is counted, not measured. Each pixel of each smaller level reads 49 taps instead of 13, when
the chain is made. An AreaLight3D showing a ViewportTexture makes its chain every frame. For a 512 × 256 picture that is
about 2.1 million taps a frame over all its levels, against 0.6 million.

The suite: 305 of 306 scenes (1 new: the `mobile_gaussian_mips` group) identical to their goldens and `gi_cover` 1 level
off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the Mobile groups included; the
release template's pictures identical to the editor build's; no errors. In two runs: the first reached its time limit
after 284 scenes, slowed by the next milestone's build beside it; the other 22 ran alone (5 minutes); the captures of
both compared as the suite compares them.

## Decision

KEEP, off by default: the chain costs about four times as many taps. With the option, an area light's texture lights a
room on Mobile as it does on Forward+.

## Rejected

* **Two separable passes.** They would need a second texture per level, and the single pass already reproduces the
  compute version exactly here.

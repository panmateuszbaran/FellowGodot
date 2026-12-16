# 0599 — the Mobile renderer's glow as Forward+'s

Status: **KEEP** (`post/mobile_glow`, off, start-up) · Branch `fellow/geometry` · Code:
* `servers/rendering/renderer_rd/effects/copy_effects.{h,cpp}`: `fellow_gaussian_glow_raster()`, a raster pass with the
  compute glow's kernel (`BLUR_MODE_FELLOW_GAUSSIAN_GLOW` and its auto exposure variant, compiled only with the option);
* `servers/rendering/renderer_rd/shaders/effects/blur_raster.glsl`: the pass (`MODE_FELLOW_GAUSSIAN_GLOW`);
* `servers/rendering/renderer_rd/renderer_scene_render_rd.cpp`: Forward+'s glow levels made with it on Mobile, and the
  tonemapper given them;
* `servers/rendering/renderer_rd/effects/tone_mapper.{h,cpp}`, `shaders/effects/tonemap_mobile.glsl`: the levels
  gathered with their weights and, with bicubic upscaling, as `tonemap.glsl` gathers them;
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `mobile_glow` group.

## Problem

After milestone 440 the largest gap between Mobile and Forward+ outside GI was `glow_levels`, 0.61 levels, an emissive
sun's halo narrower on Mobile. The two renderers make glow differently:
* **Forward+** blurs each level from the one above with the compute glow (`copy.glsl`, `MODE_GLOW`). That is a 9 × 9
  gaussian whose first pass tonemaps each tap by its luminance, untonemaps the sum, and applies the exposure, the HDR
  threshold, the bloom and the luminance cap. The tonemapper then samples each level the environment weights (bicubic
  with `rendering/environment/glow/upscale_mode`) and adds them.
* **Mobile** has no compute there. It blurs a chain down with a 4-tap kernel and back up with another 4-tap one,
  blending in each level's weight on the way, and the tonemapper reads the one texture at the top.

## Change

`rendering/fellow/post/mobile_glow` (off, read at start-up). With it:
* **The levels.** Mobile makes Forward+'s glow levels in the same textures. Each level is one raster pass with the
  compute glow's arithmetic:
  * 9 × 9 bilinear taps at the destination's pixel centres;
  * the weights summed in the compute version's order: the centre, +1 to +3, −1 to −3, then ±4;
  * its clamp of a tap to the destination's edges, which keeps the tap's parity;
  * in the first pass, the luminance tonemapping, the exposure, the auto exposure (Mobile's own, decision 0537), the
    threshold, the bloom and the cap.

  The light is read and written at the buffers' scale, so the pass works with Mobile's 10-bit buffers too.
* **The tonemapper.** Mobile's tonemapper reads all the levels. Two specialization constants (25 and 26) make it gather
  them with their weights, bicubic or not, as `tonemap.glsl` does. The levels' weights and the texture's size are
  added to its push constants, which grow from 80 to 128 bytes.

Off, the glow is stock's and the tonemapper's extra constants are false. The push constants are larger either way.

## Measurements

Every base scene on Mobile (lavapipe, full precision, its volumetric fog, light clusters, float buffers, gaussian mips
and DFG on) against Forward+'s goldens, levels mean (pixels more than 16 levels off):

| scene | before | with this option |
|---|---:|---:|
| `glow_levels` | 0.609 (4) | **0.000** (0) |
| `background_color` | 0.059 (89) | **0.000** (0) |
| `materials` | 0.331 (537) | **0.249** (487) |

* **`glow_levels` and `background_color` are Forward+'s pictures pixel for pixel.** No channel of any pixel is a level
  apart.
* **The other 58 base scenes measure exactly as before**: they have no glow.
* **Mobile's mean without the GI scenes** goes from 0.028 to **0.015** levels. 39 of the 61 scenes are within half a
  thousandth of a level of Forward+'s, 8 of them pixel for pixel.
* **`materials`** keeps 0.25 levels, around its metal ball and its transparent ball, not in the glow. Its environment
  enables screen-space reflections, ambient occlusion and indirect light, which Forward+ draws and Mobile does not
  have.

No GPU here, so the cost is counted, not measured:
* each pixel of each glow level reads 81 taps;
* stock reads 4 going down and 4 going up;
* the tonemapper reads each weighted level, 16 taps a level with bicubic upscaling.

Stock's chain was designed to save bandwidth on tile-based GPUs.

The suite: 318 of 319 scenes (3 new: the `mobile_glow` group) identical to their goldens and `gi_cover` 1 level off in
0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the Mobile groups included (their
tonemapper's larger push constants change no pixel); the release template's pictures identical to the editor build's; no
errors; 102 minutes.

## Decision

KEEP, off by default: it costs more than stock's chain, which Godot chose for phones. With it, Mobile's glow is
Forward+'s.

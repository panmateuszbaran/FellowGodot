# 0537 — auto exposure on the Mobile renderer (post/exposure/mobile)

Status: **KEEP** · Branch `fellow/geometry` · Code: `shaders/effects/tonemap_mobile.glsl` (the measured luminance at
binding 10, specialization constant 24), `effects/tone_mapper.{h,cpp}` (its bit, texture and scale; the Adreno bit moves
to 25), `shaders/effects/luminance_reduce_raster.glsl` (each block read whole), `renderer_scene_render_rd.cpp` (the
histogram on Mobile into a texture of its own), `fellow_settings.{h,cpp}` (`post/exposure/mobile`) · Check: the
regression suite (`exposure/exposure`, `mobile_exposure/exposure`, `mobile_exposure_histogram/exposure` new)

## Problem

Godot's camera attributes have an auto exposure: the renderer measures the scene's average luminance and the tone
mapper scales the exposure to it. The class reference says it works on Forward+ only. On the Mobile renderer stock Godot
still does the work, but throws the result away:
* it measures the luminance every frame, with a raster version of the reduction;
* it leaves its post-processing subpass for it, because "auto exposure is not supported when using subpasses";
* and then its tone mapper, `tonemap_mobile.glsl`, never reads the measurement: it has no auto exposure at all.

A dim room with a bright opening, auto exposure on, shows the gap. Forward+ adapts and shows the room at a mean of
176.7 levels. Mobile draws it at the fixed exposure, at 101.9: a mean difference of 74.8 levels, every pixel more than
16 levels off.

## Change

* **The setting.** `rendering/fellow/post/exposure/mobile` (off by default) makes Mobile apply the camera attributes'
  auto exposure. It is opt-in because stock Mobile ignores the attribute: a project made for it would change.
* **Mobile's tone mapper** reads the measured luminance and scales the exposure as `tonemap.glsl` does, under
  specialization constant 24:
  * the texture is at binding 10 of set 0 (Mobile keeps one set for Mali);
  * the exposure's scale goes in the free fourth component of decision 0536's uniform buffer, since the push constants
    are full.

  FXAA and the local exposure now use the adapted exposure, as on Forward+. The bit is never set in the subpass, which
  stock already leaves when auto exposure is on.
* **Stock's raster reduction, fixed.** With the measurement used, its errors showed: the room came out 17.6 levels
  darker than on Forward+. The shader took each block's position from the pixel's centre, so it read only a quarter of
  each 8 × 8 block. In its last pass, from 8 × 4 to one pixel, it read only the bottom-right quarter of the screen. It
  also took the brightest channel of the block's average, where the compute reduction averages each pixel's brightest
  channel. Each destination pixel now reads its whole block from `gl_FragCoord`, and the first pass averages the
  brightest channels. Before this setting nothing read the raster reduction's result, so no stock image changes.
* **The histogram (decision 0105) on Mobile.** With `post/exposure/histogram` on too, Mobile runs FellowEngine's
  histogram. Stock's luminance buffers there are render targets, not storage images, so the histogram adapts a 1 × 1
  texture of its own (cleared, so that the first frame adapts at once), which the tone mapper reads.

## Measurements

The cloud container, lavapipe, 512x288, Mobile in full precision. The new `exposure` scene is a dim room with a bright
opening. Each Mobile picture is compared with Forward+'s, rendered with the same settings:

| Mobile | its mean (levels) | Forward+'s | mean difference | pixels > 16 levels off |
|---|---|---|---|---|
| stock (no auto exposure) | 101.9 | 176.7 | 74.84 | 147 456 (all) |
| `post/exposure/mobile`, stock's raster reduction | 159.1 | 176.7 | 17.62 | 141 696 |
| the same, the reduction reading its whole blocks | 173.8 | 176.7 | 2.95 | 402 |
| with `post/exposure/histogram` (both renderers) | 189.3 | 196.8 | 7.48 | 402 |

* **The histogram.** Mobile's histogram leaves the room a little darker than Forward+'s: 7.5 levels, as a mean shift
  over the whole picture, not in a few pixels. A likely cause is Mobile's 10-bit colour buffer, which holds the bright
  opening differently from Forward+'s, so that the percentiles see other values. Not investigated further.
* **The 402 pixels** are the same in both rows: the top edge of the red crate, drawn differently by the two
  renderers.
* **Forward+.** Its goldens are exact.
* **The whole suite passes** (89 scenes, 26.5 min). Three new groups:
  * `exposure`: Forward+, stock;
  * `mobile_exposure`: the setting;
  * `mobile_exposure_histogram`: the setting and the histogram.

Also new: `benchmarks/tools/mobile_cost/mobile_cost.py`. It measures what milestones 375-380's effects cost Mobile on a
GPU: the regression project's sky and fire scenes, the effects on and off, Mobile and Forward+, with the GPU's time by
pass. It was tried on lavapipe only; its numbers need a GPU, ideally a phone's.

## Decision

KEEP. Mobile pays nothing new for the measurement: stock already measured the luminance and left its subpass for it.
The tone mapper adds one texel fetch.

Not done: Mobile's glow still takes its threshold from the fixed exposure. On Forward+ the glow reads the measured
luminance too.

Rejected: the histogram writing stock's luminance buffers on Mobile. They would need the storage usage, and the raster
reduction their render-target usage.

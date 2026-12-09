# 0533 — rainbows on the Mobile renderer

Status: **KEEP** · Branch `fellow/geometry` · Code: `servers/rendering/renderer_rd/shaders/effects/fellow_rainbow_inc.glsl`
(new: the bow's arithmetic), `fellow_rainbow.glsl` (its compute entry), `fellow_rainbow_raster.glsl` (new: a draw),
`effects/fellow_rainbow.{h,cpp}` (a raster mode), `renderer_scene_render_rd.{h,cpp}` (the pass, moved from Forward+),
`forward_mobile/render_forward_mobile.{h,cpp}` · Check: the regression suite (`mobile/rain` re-blessed)

## Problem

Decision 0530 brought the rain's wet streets to the Mobile renderer. Its rain scene was then within 4.8 levels of
Forward+'s on average, and all 7 789 pixels that were more than 16 levels off were in the sky: the rainbow was
missing.

Forward+ adds the bows (decision 0134) to its colour buffer in a compute pass, as a storage image. Mobile's colour
buffer is an attachment, the same obstacle as the gas's composite (decision 0532).

## Change

* **One copy of the bow's arithmetic.** It moves into `fellow_rainbow_inc.glsl` as `fellow_rainbow_at(pos, out add)`:
  the angle from the point opposite the sun, the table, the fades, the rain's depth and the clouds' shadow. Forward+'s
  compute shader calls it and adds the result, as before.
* **A raster entry for Mobile.** `fellow_rainbow_raster.glsl` draws a full-screen triangle that returns the same light.
  The blend adds it (one, one; the buffer's alpha kept), divided by Mobile's luminance multiplier.
* **A raster mode.** `FellowRainbow(true)` compiles the raster shader on the worker threads instead of the compute one,
  and keeps a pipeline per framebuffer format.
* **One pass for both renderers.** Forward+'s `_fellow_process_rainbow()` becomes RendererSceneRenderRD's
  `_fellow_draw_rainbow()`, which finds the sun and works out the bow's light and the clouds' shadow. Forward+ calls it
  with its jittered projection and its storage colour buffer. Mobile calls it with its projection and a framebuffer of
  its colour buffer.
* **Mobile's frame.** It makes its rainbow while a rain node that can show one is active, as Forward+ does (decision
  0169). While the weather's bow is on, it does not merge the transparent pass into the opaque one, and draws the bow
  between them, before the gas (decision 0532), in Forward+'s order.

## Measurements

The cloud container, lavapipe, 512x288, Mobile in full precision.

* **The suite's rain scene** against Forward+'s golden: 4.78 → 1.04 levels mean difference. The pixels more than 16
  levels off went from 7 789 to none. The two bows are where Forward+ draws them. `mobile/rain` was re-blessed for the
  change and looked at.
* **The whole suite passes** (84 scenes, 25.2 min): Forward+'s rain scene among them is exact, so the arithmetic moved
  without a change; Mobile's other goldens are exact.

## Decision

KEEP. While it rains in sunlight, a rainy frame on Mobile now loses the merged subpasses. On a tiler that costs a
store and a load of the colour buffer. This has not been measured on a phone. `FellowRain3D.rainbow = 0` turns it off.

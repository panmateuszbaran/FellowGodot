# FellowEngine — milestone 376 report (rainbows on the Mobile renderer)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0533. The cloud container; no GPU.

## What

After milestone 373 the Mobile renderer's rain was within a few levels of Forward+'s, except that the rainbow was
missing. Forward+ adds the bows to its colour buffer in a compute pass, as a storage image; on Mobile the colour
buffer is an attachment. Milestone 375 ran into the same problem with the gas, and this milestone solves it the same
way.

* **The shader.** The bow's arithmetic moved into an include, `fellow_rainbow_inc.glsl`. Forward+'s compute pass calls
  it, and so does a new raster pass for Mobile, which draws the bow and adds it by the blend.
* **The pass.** It moved from Forward+ into the shared renderer, `_fellow_draw_rainbow()`, which finds the sun and works
  out the bow's light and the clouds' shadow. Forward+ calls it with its jittered projection and its storage colour
  buffer. Mobile calls it with its projection and a framebuffer of its colour buffer.
* **Mobile's frame.** While the weather shows a bow, Mobile draws its transparent pass separately from the opaque one
  and draws the bow between them, before the gas, in Forward+'s order. It makes its rainbow, and compiles the shader on
  the worker threads, while a rain node that can show one is active.

## Checks

* **The rain scene on Mobile, against Forward+'s golden**: 4.78 → 1.04 levels mean difference, and 7 789 → 0 pixels
  more than 16 levels off. `mobile/rain` was re-blessed and looked at.
* **Forward+'s rain scene** is exact.
* **The whole suite passes** (84 scenes).

## Next

A rainy, sunlit frame on Mobile now costs a store and a load of the colour buffer on a tiler. This needs a
measurement on a phone. Setting `FellowRain3D.rainbow` to 0 avoids it.

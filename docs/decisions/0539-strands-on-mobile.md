# 0539 — FellowHair3D's strands on the Mobile renderer

Status: **KEEP** · Branch `fellow/geometry` · Code: `effects/fellow_strands.{h,cpp}` (a composite drawn into a colour
attachment), `shaders/effects/fellow_strands_depth.glsl` (`MODE_COLOR`), `forward_mobile/render_forward_mobile.{h,cpp}`
(the strands' frame and draw), `modules/fellow_fluid/fellow_hair_3d.cpp` (Mobile allowed) · Check: the regression suite
(`mobile/hair_strands` new)

## Problem

`FellowHair3D` with `render_mode` `RENDER_MODE_STRANDS` (decision 0418) draws each strand as a line of its true width:
thin, dense hair without the ribbons' dither. A compute rasterizer adds each strand's coverage up as optical depth and
averages its light in a buffer. A compute pass then composites that buffer over the colour buffer, a storage image.

That was Forward+ only. On Mobile the node fell back to its ribbons, with a configuration warning. Mobile's colour buffer
is an attachment, so the compute composite cannot write it. The suite's `hair_strands` scene, drawn on Mobile with the
ribbons, was 1.386 levels from Forward+'s golden on average, with 2 525 pixels more than 16 levels off.

## Change

* **The composite as a raster pass.** `fellow_strands_depth.glsl` already reads the accumulation buffer in a fragment
  shader, to write the strands' depth (decision 0420). A second mode, `MODE_COLOR`, computes what the compute
  composite computes: alpha from the optical depth, and the averaged light. It outputs (light × alpha, 1 − alpha),
  the light divided by Mobile's luminance multiplier. `FellowRasterBlend` (decision 0535) blends it over the colour as
  colour × (1 − alpha) + light × alpha: the compute pass's `mix()`. `FellowStrands::render()` draws it when it is given
  a colour framebuffer, over the strands' screen rectangle.
* **The depth** is written as on Forward+: a raster pass into the depth buffer, which is an attachment on both
  renderers.
* **Mobile's frame.**
  * The strands' frame begins after the lights' buffers are filled and before Mobile decides whether to merge its
    transparent pass into the opaque one, so that a frame without strands in view keeps the passes merged.
  * They are drawn between the opaque and transparent passes, after the rainbow and before the gas volumes, in
    Forward+'s order.
  * The frame parameters are Forward+'s without what Mobile lacks: the jitter and motion vectors, SDFGI's probes, the
    volumetric fog, the virtual shadow map.
  * The sky's radiance is taken as it stands, as for the gas (decision 0538).
* **The node** draws strands on Mobile too (Forward+ or Mobile, no MSAA or XR). Its configuration warning is left for
  Compatibility.

Not changed: the terrain's grass blades (`FellowTerrainFoliage.strand_range`, decision 0422) stay Forward+'s. They hide
the grass meshes within their range through a MultiMesh's per-instance ranges (decision 0122). Only Forward+'s instance
culling applies those ranges, so on Mobile the meshes would still be drawn over the blades. That was tried in the
terrain check: meshes and blades both drawn.

## Measurements

The cloud container, lavapipe, 512x288, Mobile in full precision, the suite's `hair_strands` scene against Forward+'s
golden:

| Mobile | mean difference (levels, over the channels) | pixels more than 16 levels off |
|---|---|---|
| before (the ribbons) | 1.386 | 2 525 |
| after (the strands) | 0.716 | 0 |

* **The picture.** The same long dark hair, its strands and highlights, as on Forward+. It was looked at.
* **`mobile/hair_strands`** is a new golden. Forward+'s `hair_strands` is exact: its compute composite is unchanged.
* **The whole suite passes** (90 scenes, 32.5 min).

## Decision

KEEP. The cost on a phone is to be measured. The rasterizer's compute passes cost what they cost on Forward+, and a
frame with strands in view ends Mobile's merged opaque and transparent pass, like the gas and the rainbow.

# 0532 — gas volumes drawn on the Mobile renderer

Status: **KEEP** · Branch `fellow/geometry` · Code: `servers/rendering/renderer_rd/effects/fellow_gas.{h,cpp}` (a
composite drawn into a colour attachment), `shaders/effects/fellow_gas_composite.glsl` (new),
`forward_mobile/render_forward_mobile.{h,cpp}`, `renderer_scene_render_rd.{h,cpp}` (the effects' lighting, moved from
Forward+), the warnings of `FellowGasVolume3D` and `FellowBurnable3D` · Check: the regression suite (`mobile/fire` new),
a burning log on both renderers

## Problem

`FellowGasVolume3D`'s smoke and fire, and so `FellowBurnable3D`'s flames, were simulated on the Mobile renderer but
not drawn: a campfire was its light on the ground and nothing above it. Decision 0526's sweep listed it as the Mobile
renderer's largest missing feature.

Forward+ draws the gas in two compute passes after the opaque pass:
1. a half-resolution trace into textures of its own;
2. a composite that writes the result into the colour buffer as a storage image.

Mobile's colour buffer is not a storage image, because tilers keep it an attachment. Mobile also usually merges the
transparent pass (and the post-processing) into the opaque pass as subpasses, so there is no point between them where
anything else can run.

## Change

* **The composite as a draw.** `fellow_gas_composite.glsl` is the compute composite's arithmetic as a fragment shader:
  * the same depth-weighted upsampling of the four nearest traced samples;
  * a full-screen triangle drawn over the traced rectangle;
  * blended as colour × transmittance + light (source factor one, destination factor source alpha), the buffer's alpha
    kept;
  * the light divided by Mobile's luminance multiplier, because its buffer holds the light halved.

  `FellowGas::render()` takes a colour framebuffer and draws the composite into it instead of dispatching the compute
  one. There is one pipeline per framebuffer format, made at first use. The shader's version is made for Godot's shader
  baker as Forward+'s are, and Mobile now overrides `fellow_create_versions_for_baking()`.
* **Mobile's frame.** When gas rendering is on and a volume exists (one view, no MSAA, not a reflection probe), the
  transparent pass and the post-processing are not merged into the opaque pass. Between the two passes, after the sky
  and the pre-transparent compositor effects and before the screen texture's copy (as on Forward+), Mobile:
  * lights the frame's volumes as Forward+ does;
  * traces them (the same compute pass and textures);
  * draws the composite into a framebuffer of its colour buffer.
* **Shared lighting.** `FellowRTLighting`, `_fellow_rt_lighting()` and `_fellow_first_directional_light()` move from
  RenderForwardClustered to RendererSceneRenderRD unchanged. They give the sun and the environment's light in the scene
  shader's units, and both renderers use them.
* **Not on Mobile.** The smoke's shadow on the scene: Forward+ puts it in its depth pre-pass's shadow mask, and Mobile
  has no pre-pass. The smoke itself is still darkened by the sun's shadow map. There is also no TAA jitter (Mobile has
  no TAA) and no virtual shadow map.
* **Warnings.** The volume's and the burnable's warnings (and the volume's log line) now name Compatibility alone.

## Measurements

The cloud container, lavapipe, Mobile in full precision (`debug/mobile_full_precision`, decision 0524).

* **The suite's `fire` scene** (512x288) against Forward+'s golden. Before: a mean of 1.34 levels and 2 067 pixels
  more than 16 levels off, the whole plume missing. After: 0.79 and 380, the rest being the plume's shadow on the
  ground. The 3 895 pixels the change touches all lie inside the plume's box. No engine error. The picture is the
  `mobile` group's new golden.
* **A burning log** (a FellowBurnable3D fed by a FellowGasVolume3D, 1280x720, 6 s): the flames, the plume and the
  log's glowing char look as on Forward+, all but the shadow, with no error. The log line "simulated but not drawn" is
  gone.
* **Without volumes** Mobile's frame is unchanged: it decides the pass split only when a volume exists. The whole
  suite passes (84 scenes, 27.3 min): the other Mobile goldens and all of Forward+'s are exact, so moving the lighting
  code changed nothing.
* **Not measured:** the cost on a phone. A frame with smoke loses the merged subpasses (on a tiler the colour buffer
  goes to memory and back once) and draws one full-screen pass over the plume's rectangle.

## Decision

KEEP. A frame without gas pays nothing. Gas costs what its pass split costs, and on a phone that is to be measured.

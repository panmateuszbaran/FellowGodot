# 0536 — bloom, light shafts, lens flare, local exposure, white balance and the lens effects on the Mobile renderer

Status: **KEEP** · Branch `fellow/geometry` · Code: `shaders/effects/tonemap_mobile.glsl` (Forward+'s grading, local
exposure, lens dirt and lens effects), `effects/tone_mapper.{h,cpp}` (the Mobile tone mapper's specialization bits,
push constants and uniforms; the uniform buffer's update shared with Forward+'s), `renderer_scene_render_rd.cpp` (the
local exposure's, bloom's and shafts' passes without the storage condition; the thresholds in the colour buffer's
units; the subpass's lens values), `forward_mobile/render_forward_mobile.cpp` (when Mobile leaves its post-processing
subpass) · Check: the regression suite (`mobile_post/sky` re-blessed, `mobile_lens/sky` new)

## Problem

After decision 0535, Mobile drew the post sky scene's atmosphere and clouds as Forward+ does, but none of the post
group's other settings: no bloom, no light shafts, no local exposure, no vignette. Its picture still differed from
Forward+'s golden by 6.62 levels (the mean over the channels), and 22 670 of 147 456 pixels had a channel more than 16
levels off.

Decision 0535 put this down to the shared post process running these effects only where the colour buffer can be a
storage image. That was half of it. Removing that condition changed nothing on its own: the picture stayed the same to
the level. Mobile tone maps with its own shader, `tonemap_mobile.glsl`, which had none of FellowEngine's additions to
`tonemap.glsl`:
* the grading: white balance (decision 0114), bloom (0112), lens flare (0113), light shafts (0116), lens dirt on the
  bloom (0111);
* the local exposure (0106) and the additive lens dirt on Godot's glow (0111);
* the lens effects: chromatic aberration, vignette and film grain (0079).

None of this reached Mobile. Its settings were silently ignored there.

## Change

* **The passes.** The local exposure's grid and blur, the bloom, its flare and the light shafts are compute passes.
  They read the colour buffer and write textures of their own, so they need no storage image. The shared post process
  now runs them on Mobile too. The exposure histogram (0105) still needs one: it writes stock's luminance buffers.
* **Thresholds.** Mobile stores the scene divided by its luminance multiplier (2 with its 10-bit buffer). The flare's and
  shafts' thresholds are divided by it, so that they cut at the same light as on Forward+. The bloom has no threshold.
  On Forward+ the multiplier is 1 and nothing changes.
* **Mobile's tone mapper.** `tonemap_mobile.glsl` takes `tonemap.glsl`'s code for these effects, line for line, in the
  same order:
  * the grading before the luminance multiplier;
  * the local exposure after the exposure;
  * the lens dirt with the glow;
  * the vignette after the post-tonemap glow;
  * the grain after the conversion to sRGB.

  Its uniforms go on set 0 with the rest, because Mobile's shader keeps everything there for Mali (GH-114785):
  * bindings 4 and 5 for the local exposure's grid and blur;
  * binding 6 for the uniform buffer;
  * bindings 7 to 9 for the bloom, the flare and the shafts.

  Each path sits behind a specialization constant (18-23), so a frame without these effects runs stock's code. The
  lens values replace three floats of padding in the push constants, which stay 80 bytes. The Adreno workaround's bit,
  which must be the last, moves from 18 to 24.
* **Shared code.** The uniform buffer's update becomes one function used by both tone mappers.
* **The subpass.** Mobile tone maps in a subpass of its scene pass when nothing needs the finished image. The vignette
  and film grain need nothing but the pixel, so they work there too. The other effects take Mobile out of the subpass:
  * the bloom, shafts, flare and local exposure need their passes;
  * the chromatic aberration reads other pixels;
  * the white balance needs the uniform buffer, which cannot be written while the subpass's draw list is open.
* **MSAA.** With MSAA, Mobile resolves its depth buffer when the light shafts are on, because they look for the sky in
  it.

## Measurements

The cloud container, lavapipe, 512x288, Mobile in full precision, the suite's sky scene. All pictures are compared
with Forward+'s, rendered with the same settings:

| settings | Mobile before | Mobile after | pixels > 16 levels off, before → after |
|---|---|---|---|
| the post group's (bloom, shafts, local exposure, vignette, atmosphere, clouds) | 6.62 | 0.92 | 22 670 → 0 |
| the same, plus chromatic aberration 0.01, white balance 4500 K and tint 0.1, lens flare 1 | — | 0.88 | 0 |
| the same as the post group, with MSAA 2x | — | 0.92 | 0 |
| vignette 0.5 alone (Mobile's subpass) | — | 0.92 | 0 |

The table's levels are the mean difference over the channels.

* **What is left.** The remaining 0.92 is the renderers' own difference in the plain scene: the same with nothing on
  but a vignette. It is 0.2 in the sky and 2.0 on the ground.
* **The subpass's grain.** Film grain 0.05 adds the same amount to both renderers: 3.23 and 3.22 levels, the maximum
  channel's mean.
* **MSAA.** With MSAA the clouds are off on both renderers, as they need a single sample (decision 0109).
* **Forward+.** Its goldens are exact.
* **The whole suite passes** (86 scenes, 23.7 min). `mobile_post/sky` is re-blessed. `mobile_lens/sky` is new: the Mobile
  renderer's subpass with the vignette and film grain.

## Decision

KEEP. Mobile now draws every FellowEngine post setting Forward+ draws, except the exposure histogram and the
sharpening, which needs TAA (not on Mobile).

On a phone, the bloom, light shafts, local exposure, chromatic aberration or white balance cost Mobile its
post-processing subpass: one more full-screen pass and the colour buffer stored and read back. The compute passes cost
what they cost on Forward+, at the internal resolution. This is still to be measured on a GPU. The settings are off by
default, and the vignette and grain stay in the subpass.

Rejected:
* **Only removing the storage condition.** The textures were made, but Mobile's tone mapper never read them.
* **White balance in the subpass** through 36 more bytes of push constants (116 of the 128 a device must allow). Every
  Mobile frame would push them, for a setting most projects leave at 6500 K.

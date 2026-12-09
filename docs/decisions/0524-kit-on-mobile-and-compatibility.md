# 0524 — The prototyping kit on Mobile and Compatibility

Status: **KEEP** (the kit, tools; a fix to decision 0521; a diagnostic setting) · Branch `fellow/geometry` · Code:
`tools/fellow_agent/proto/proto.gd` (`environment()`), `tools/fellow_agent/proto_arena/` (a play step),
`forward_mobile/render_forward_mobile.{h,cpp}` (the weather's block written before the draw lists),
`forward_mobile/scene_shader_forward_mobile.cpp` and `servers/rendering/fellow_settings.cpp`
(`rendering/fellow/debug/mobile_full_precision`) · Check: `fellow_agent.py play --renderer gl_compatibility|mobile`
on the five examples

## Problem

A game made with the prototyping kit is meant to be shared, and on the web it would run on the Compatibility renderer
(phones: Mobile). The kit's examples had been played headless and on Forward+ only.

## Findings

The five examples' `play` steps, drawn (lavapipe and llvmpipe):

* **Compatibility**: all pass, no engine error. The 3D ones washed out: pale grounds, pastel figures (the 2D one the
  same as on Forward+). The presets `day` and `dusk` light with SDFGI on Forward+, which neither Mobile nor
  Compatibility has, and the whole sky then lit every surface unoccluded; on Compatibility the sky's ambient light is
  also about twice Forward+'s without SDFGI (the racing example's frame: 115 without ambient light, 150 with the sky's;
  Forward+ 94 with SDFGI, 109 without).
* **Mobile**: the three examples with grass failed with "Updating buffers is forbidden during creation of a draw list"
  four times a frame — decision 0521's bug: the render pass's uniform set, made again for the alpha pass inside the
  opaque pass's draw list, asked the weather for its block, which rewrites it every frame while the wind blows.
* **Mobile on lavapipe**: the sun lit nothing but per-vertex (`flat`) materials. A minimal scene reproduces it — a
  plane and a box, a sun, a procedural sky: the ground (40, 96, 79) against Forward+'s (152, 206, 136). It needs the
  half-precision shader variants (Mobile's default where the device has half precision) and a material with Burley
  diffuse, GGX specular and the sky's ambient light together: any one of `specular_mode` disabled, Lambert diffuse or
  `disable_ambient_light` restores the sun, as does full precision (150, 204, 131). FellowEngine off changes nothing.
  A `light()` function sees the sun's colour, direction and attenuation as they should be. Whether a GPU's half
  precision (or stock Godot's on lavapipe) does the same is not known: no stock build or GPU at hand. (Decision 0526:
  probes show `light_compute()` adding nothing while the same arithmetic inline does — a miscompile, by the look of
  it.)
* The arena's play step "a sound on V" asserted `blip.playing`, true only while the 0.09 s sound lasts in wall time —
  it failed on the slower renderers (once on Forward+ too).

## Change

* `P.environment()`: where the preset lights with SDFGI and the renderer is not Forward+, the ambient light is the
  sky's horizon colour at energy 0.25 (a dim fill, as SDFGI's occluded sky) instead of the whole sky.
* Mobile writes the weather's block once at the scene's start, before any draw list; the passes' uniform sets use it.
* `rendering/fellow/debug/mobile_full_precision` (off, start-up): Mobile's scene shaders in full precision — for
  checking the Mobile renderer on lavapipe.
* The arena counts its view switches' sounds (`blips`) and the step asserts the count.

## Measurements

The four 3D examples' `play` screenshots, their mean brightness (0-255, below the HUD) and blue less red, before and
after `environment()`'s fill; Mobile in full precision (lavapipe), Compatibility on llvmpipe:

| example | Forward+ | Compatibility before → after | Mobile before → after |
|---|---|---|---|
| example (meadow) | 78 / +0 | 101 / +7 → 96 / +2 | 83 / +4 → 80 / +0 |
| arena | 117 / +4 | 160 / +11 → 151 / +4 | 121 / +8 → 116 / −0 |
| square | 117 / −10 | 153 / +10 → 142 / −1 | 128 / +3 → 121 / −11 |
| racing | 94 / +3 | 130 / +18 → 123 / +12 | 100 / +11 → 97 / +5 |

Mobile now within 4 % of Forward+ and of its tint; Compatibility's blue cast gone and 5-7 % darker, still 23-31 %
brighter than Forward+ (its direct light). Forward+'s screenshots the same as before within one level (its run-to-run
noise); the 2D example the same on all three.

All five examples' play steps pass drawn on Compatibility, Mobile (half and full precision) and Forward+ — on Mobile
only after the weather's fix (before: 4, 8 and 5 steps with errors in the example, the arena and the square). The
regression suite's `meadow` on the three renderers identical to its goldens; the toolkit's selftest 64 of 64.

## Decision

KEEP.

## Not done

* Compatibility's remaining brightness (its direct light alone is about a quarter brighter than Forward+'s on these
  scenes: a renderer difference, not the kit's — Forward+ with FellowEngine off draws the racing and square examples as
  bright as with it on, 95 and 116 against 94 and 117, so the difference is stock's renderers').
* The half-precision finding on a real GPU (the RTX's Mobile renderer; a phone).
* The web export itself (Emscripten).

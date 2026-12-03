# 0461 — Sized lights' soft shadows through their virtual maps

Status: **KEEP** (under decision 0459's option `rendering/fellow/shadows/virtual/local_lights`, off) · Branch
`fellow/geometry` · Code: `scene_forward_clustered.glsl` (`fellow_vsm_local_shadow()` and its helpers; binding 63),
`shaders/effects/fellow_virtual_shadow.glsl` (`MODE_MARK_LOCAL`: the search's pages), `renderer_scene_cull.cpp` (a light's
size), `render_forward_clustered.cpp` (the requests read back after the transparent pass) · Check:
`benchmarks/tools/spot_vsm/` (`--soft=1`, `--mode=ball`, `--ballspot=1`, `--downspot=1`, `--noshadow=1`) and decision
0457's scene on lavapipe against shadowed point lights spread through the light's ball; the suite's `vsm_local/soft_lights`

## Problem

Decisions 0459 and 0460 left lights with a size (soft shadows) to the atlas's PCSS — among them the osteria's chandelier,
the showcase's only shadowed local light. Godot's PCSS estimates the penumbra from normalized atlas depths over a kernel
scaled by the receiver's distance; on thin casters its penumbrae come out far too narrow and dark (a lattice's shadow
under a 0.2 m light: a dark grid where 64 points through the light's ball give a faint one).

## Change

With a light's size R (its radius times its shadow blur; 0 without a blur), PCSS in the map's tangent space (x / depth),
where a blocker at depth d_b occludes a receiver at depth d_r from the light's disk within R (1/d_b − 1/d_r) of it:

* **Blocker search**: 16 taps (a Vogel disk turned per pixel and frame) within R (1/(0.3 d_r) − 1/d_r) — blockers down to
  0.3 of the receiver's depth — on the mip whose texels are an eighth of that radius (the marking pass asks for those
  pages with the pixel's own). Each tap compared with the receiver's plane along its direction (decision 0457's idea),
  so a slanted receiver does not find itself.
* **Penumbra**: R (1/d̄_b − 1/d_r) from the blockers' mean depth; narrower than a texel of the pixel's mip, the hard
  comparison of decision 0459.
* **Filter**: 16 taps over it, each a bilinear comparison against the receiver's plane, on the finest resident mip from
  the one whose texels are a quarter of its radius up to the search's. Pages the filter finds missing are asked for by
  the colour pass itself (binding 63: the local maps' request bits, now read back after the transparent pass), as the
  marking cannot know the blockers' depth.

The atlas's PCSS remains the fallback where a map's pages are not resident.

## Measurements

Lavapipe, 960 × 540, the frame after 60 (30 for decision 0457's scene). The references: 64 lights without a size spread
through the light's ball, each 1/64 of its energy, their shadows from the atlas at 2048 texels (16384, 64 shadows).

| scene | stock PCSS (atlas) | **through the maps** |
|---|---|---|
| spot light 0.2 m, a lattice of 2 cm bars: mean colour difference · 99th percentile | 4.04 · 63 | **1.51 · 19** |
| the same, a fence of 3 cm slats | 9.78 · 107 | **2.29 · 27** |
| decision 0457's scene, an omni light 0.4 m (boxes, a ramp, a pole) | 0.26 · 7 | **0.22 · 6** |
| the same with a spot light | 1.10 · 12 | **0.89 · 10** |
| omni light 0.2 m over the lattice: mean |shadow factor − the reference's| | 0.156 | **0.068** |
| a sized spot light pointing down from the same place | 0.329 | **0.064** |

For the omni light over the lattice the 64 omni lights' own paraboloids at 2048 texels lose much of the 2 cm bars
(shadow factor 0.78 where 64 spot lights pointing down from the light's ball give 0.61, through the atlas or the maps
alike): the reference there is the spot lights' shadow factor (each arm over itself without shadows). Stock's PCSS
leaves a dark grid (0.53); the maps' 0.60.

The pages: 79-96 a view with a sized light (a few more than hard: the search's coarse mip, and three the filter asked
for); at rest none drawn. Without the filter's own requests the picture differs (it falls back to the search's coarser
mip). GPU time not measured: 16 search taps and 16 bilinear filter taps (80 texels, each with its page's entry) a pixel
and light against stock's 2 × the penumbra samples.

The regression suite: `vsm_local` takes `soft_lights` (two sized omni lights and a sized spot light: softer, smoother
shadows than stock's PCSS); `vsm_local/spot_shadows` 1 level in 4 pixels from the hard path's refactor; both blessed
after a look.

## Decision

KEEP under the option: sized lights' soft shadows through their maps are closer to the reference than stock's PCSS in
every scene measured. With it every shadowed omni and spot light of the showcase can use the maps; the RTX job (m306a)
times the osteria with them.

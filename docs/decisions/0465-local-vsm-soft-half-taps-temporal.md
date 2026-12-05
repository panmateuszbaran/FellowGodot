# 0465 — The local virtual maps' soft filter takes every other tap under a temporal filter

Status: **KEEP** (under decision 0459's option `rendering/fellow/shadows/virtual/local_lights`,
off, and decision 0410's setting `shadows/virtual/soft_half_taps_temporal`, on; changes the image under TAA only) ·
Branch `fellow/geometry` · Code: `forward_clustered/render_forward_clustered.cpp` (the local maps' header's flag 1 where
the view has TAA, FSR 2/3 or MetalFX's temporal upscaler), `scene_forward_clustered.glsl` (`fellow_vsm_local_shadow()`'s
filter) · Check: `benchmarks/tools/spot_vsm/` (`--taa=1`, `--halftaps=0`) on lavapipe against the 64-light reference;
the regression suite's `vsm_local` group

## Problem

Decision 0463 left a sized light's lookup through its virtual maps 2.2 ms over the atlas's PCSS in the osteria's opaque
pass (RTX, 1080p): 16 blocker-search taps and 16 bilinear filter taps a pixel. Decision 0410 halved the sun's map's
filter under a temporal filter: its rotation turns every frame and the frames between fill in the rest.

## Change

Where the view has a temporal filter and `soft_half_taps_temporal` is on (the sun's setting), the local maps' soft filter
takes taps 0, 2, 4 … 14 of its 16 (the header's flag 1). Without one, every tap as before.

## Measurements

Lavapipe, 960 × 540, the lab with TAA after 150 frames, the mean colour difference from the reference (64 lights without
a size through the light's ball, TAA too) · 99th percentile · pixels over 16 levels:

| view | every tap | **every other tap** |
|---|---|---|
| the lattice's shadow under a sized spot light | 1.278 · 15 · 0.73 % | **1.246 · 15 · 0.70 %** |
| the fence's | 1.665 · 20 · 1.98 % | **1.789 · 21 · 2.33 %** |

The two 0.36 and 0.58 levels apart on average. Without TAA the same pixels as before. The suite (no TAA in its scenes):
the `vsm_local`, `contact_local`, `stock_soft` groups and two base scenes with the template as their goldens.

RTX (job m323a, milestone 323): the osteria inside at 1080p through the local maps (TAA on), three runs a build
interleaved (each build's first run left out: its pipelines compiled), the mean GPU time a frame over 600 frames:
m313a's build (every tap) 12.01 ms (11.56-12.24), this one 11.38 (10.78-11.68): **−0.63 ms**. Through the atlas the two
builds 9.41 and 9.40 (nothing else in the frame changed). The local maps still 2.0 ms over the atlas.

## Rejected

* **The blocker search shared by pixel quads** (decision 0400's way for the sun's: each pixel of a 2 × 2 quad on the same
  map with receivers within a tenth of their distance takes four of the sixteen taps, the quad sums them): the fence's
  penumbrae speckled — 2.29 → 3.58 levels from the reference on average, the 99th percentile 27 → 72 (lavapipe, without
  TAA); the lattice 1.48 → 1.53. A thin caster's blockers differ from pixel to pixel; four taps each are too few.

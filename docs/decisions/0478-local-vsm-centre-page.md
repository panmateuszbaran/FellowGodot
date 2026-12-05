# 0478 — The local virtual maps' soft filter reads the page under the receiver once

Status: **KEEP, pending the RTX's timing** (under decision 0459's option `rendering/fellow/shadows/virtual/local_lights`,
off; the same pictures) · Branch `fellow/geometry` · Code: `shaders/forward_clustered/scene_forward_clustered.glsl`
(`fellow_vsm_local_page()`, `fellow_vsm_local_texel_c()`, `fellow_vsm_local_bilinear_c()`,
`fellow_vsm_local_centre_page()`; the blocker search and the filter in `fellow_vsm_local_shadow()`),
`forward_clustered/render_forward_clustered.cpp` (scene shader experiment 26) · Check: `benchmarks/tools/spot_vsm/` on
lavapipe against the build before; the regression suite

## Problem

Job m326a (milestone 323's build on the RTX, the osteria inside at 1080p, the passes' GPU times): the local virtual maps
cost 2.05 ms a frame over the shadow atlas — the opaque pass +1.07 ms (the chandelier's sized light's lookup), the
maps' pages drawn +0.72, marked +0.20, the transparent pass +0.15. The lookup's soft shadow (decision 0461) takes 16
blocker-search taps and 8 (under TAA, decision 0465) or 16 filter taps a pixel, and each tap reads the map's page table
(a storage buffer) before it can fetch its texel from the pool: a chain of two dependent reads a tap.

## Change

The taps lie within a few texels of the receiver (the search's radius about 8 texels of its mip, the filter's about 4)
in pages of 128 texels: most fall in the page under the receiver. The blocker search and each filter mip read that
page's table entry once (its texels' origin in the pool) and use it for every tap that falls in it; a tap in another
page reads its own entry as before. The same texels, so the same pictures; a tap's fetch no longer waits on its own
table read. Scene shader experiment 26 (`debug/scene_shader_experiments` 67108864, a diagnostic): the blocker search's
every other tap under a temporal filter, to measure what the search costs.

## Measurements

Lavapipe, `spot_vsm.gd --mode=vsm` at 960 × 540 after 60 frames — a sized spot light over the lattice and over the fence,
with TAA, a sized omni light, two lights with the ball orbiting: the same pixels as the build before in all five. The
image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one level).

RTX: queued (job m326b: the osteria, m325a's build against this one, the passes, experiment 26).

## Decision

KEEP: the same pictures; the RTX's timing to come.

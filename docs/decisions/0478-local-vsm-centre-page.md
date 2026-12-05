# 0478 — The local virtual maps' soft filter reading the page under the receiver once: no faster (reverted)

Status: **REJECTED** (reverted in milestone 326: the engine's code as milestone 325's) · Branch `fellow/geometry` · Code
(as tried, commit 01ef4fb7ef): `shaders/forward_clustered/scene_forward_clustered.glsl`
(`fellow_vsm_local_page()`, `fellow_vsm_local_texel_c()`, `fellow_vsm_local_bilinear_c()`,
`fellow_vsm_local_centre_page()`), `forward_clustered/render_forward_clustered.cpp` (scene shader experiment 26) ·
Check: `benchmarks/tools/spot_vsm/` on lavapipe; the regression suite; jobs m326a and m326b on the RTX

## Problem

Job m326a (milestone 325's build on the RTX, the osteria inside at 1080p with pass timestamps): the local virtual maps
cost 2.05 ms a frame over the shadow atlas — the opaque pass +1.07 ms (the chandelier's sized light's lookup), the
maps' pages drawn +0.72, marked +0.20, the transparent pass +0.15. The lookup's soft shadow (decision 0461) takes 16
blocker-search taps and 8 (under TAA, decision 0465) filter taps a pixel, and each tap read the map's page table (a
storage buffer) before it could fetch its texel from the pool: two dependent reads a tap.

## What was tried

The taps lie within a few texels of the receiver (the search's radius about 8 texels of its mip, the filter's about 4)
in pages of 128 texels: most fall in the page under the receiver. The blocker search and each filter mip read that
page's table entry once and used it for every tap in that page (a tap elsewhere read its own): the same texels, the
taps' fetches no longer each behind a table read. And, as a diagnostic (scene shader experiment 26), the blocker
search's every other tap under TAA — what the search costs.

## Measurements

Lavapipe, `spot_vsm.gd --mode=vsm` at 960 × 540 after 60 frames (a sized spot light over the lattice and over the
fence, with TAA, a sized omni light, two lights with the ball orbiting): the same pixels as the build before in all
five. The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one
level).

RTX, job m326b, the osteria inside at 1080p, milestone 325's build against this one (runs 1-3 of 4 interleaved; each
build's first run compiles its pipelines), the mean GPU time a frame:

| | m325's build | **the page read once** | the blocker search halved (experiment 26) |
|---|---|---|---|
| through the local maps | 11.19 ms | **11.16** | 11.35 (one run) |
| through the atlas | 8.97 | 8.95 | — |
| the opaque pass alone (pass timestamps; m326a's two runs and m326b's) | 4.64, 4.64, 4.64 | 4.59 | 4.50, 4.62 |

The page read once within 0.05 ms of the way before, the blocker search halved within 0.1 ms: neither the table's reads
nor the search's taps are what the lookup costs the opaque pass. What is left: the lookup's setup and its filter's
gathers, or its code's weight on the whole colour shader (its registers) — decision 0463's experiment 23 (the lookup
compiled, never run) would tell; it was measured only before the colour passes' atomics went.

## Decision

REJECTED, reverted: 70 lines of shader for nothing measurable. Learned: the opaque pass's 1.07 ms are not in the
taps' table reads nor in the blocker search.

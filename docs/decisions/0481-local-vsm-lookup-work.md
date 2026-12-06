# 0481 — Where the local virtual maps' lookup spends the opaque pass's time (diagnostics)

Status: **MEASURED** (diagnostics: scene shader experiments 25-28; no change to the image) · Branch
`fellow/geometry` · Code: `shaders/forward_clustered/scene_forward_clustered.glsl` (`fellow_vsm_local_shadow()`),
`forward_clustered/render_forward_clustered.cpp` (the experiments' names) · Check: jobs m328a, m328b and m328c on the
RTX (the osteria inside at 1080p, `profiling/pass_timestamps`); `benchmarks/tools/spot_vsm/` on lavapipe (the
experiments' pictures)

## Problem

Decisions 0463 and 0478 left the local virtual maps 1.0-1.1 ms over the shadow atlas in the osteria's opaque pass, and
ruled out the page table's reads and the blocker search. Two explanations were left: the lookup's work, or its code's
weight on the whole colour shader (its registers, the occupancy of every pixel's shader whether it runs the lookup or
not) — decision 0463's experiment 23 (the lookup compiled but never run) would tell, and had been measured only while
the colour passes still had their atomics.

## Measurements

RTX 5070 Ti laptop, the osteria inside at 1080p, milestone 325's build (its local maps the engine's), the mean GPU time
of the frame and the passes' timestamps, runs 2 and 3 of three (each build's first run compiles its pipelines):

| | the frame | the opaque pass | the transparent pass | the shadow passes |
|---|---|---|---|---|
| through the atlas | 8.63-8.66 ms | 3.20-3.21 | 0.38 | 1.15-1.16 |
| through the local maps | 10.61-10.65 | **4.19-4.20** | 0.52 | 1.84-1.86 (marked: 0.18) |
| the maps, experiment 23 (the lookup compiled, never run: the atlas looked up) | 9.42-9.49 | **3.09-3.11** | 0.39 | 1.85-1.86 |
| experiment 17 (no positional shadow looked up at all), the atlas | 8.16-8.93 | 2.72-3.03 | 0.32-0.36 | 1.16-1.30 |
| experiment 17, the maps | 8.83-9.31 | 2.59-2.76 | 0.32-0.34 | 1.84-1.94 |

The lookup's code costs nothing compiled: experiment 23's opaque pass is the atlas's. Every millisecond is its work —
the positional shadows looked up cost the opaque pass about 0.5 ms through the atlas and 1.5 ms through the maps, three
times as much, for the osteria's six lights with maps (the chandelier sized).

Splitting the work (new experiments): bit 25 (33554432) a sized light looked up as a point light (no blocker search, no
soft filter), bit 27 (134217728) the lookup lit after its setup (the map's fields read, the receiver placed, its mip
chosen: no texel read). Their pictures on lavapipe (`spot_vsm.gd --mode=vsm --soft=1 --view=lattice`): experiment 25 the
lattice's shadow hard, 27 none, as meant. Job m328c (milestone 328's build, the same views, runs 2 and 3 of three; this
session's atlas a little slower than m328a's):

| | the frame | the opaque pass | the transparent pass |
|---|---|---|---|
| through the atlas | 9.09-9.71 ms | 3.39-3.65 | 0.40-0.43 |
| through the local maps | 10.65-11.64 | 4.18-4.63 | 0.52-0.57 |
| the maps, experiment 25 (the chandelier looked up as a point) | 10.19-10.20 | **3.20-3.21** | 0.40-0.41 |
| the maps, experiment 27 (every lookup lit after its setup) | 10.14-10.17 | **3.12** | 0.39 |

The chandelier's soft shadow is nearly all of it: looked up as a point light, the maps' opaque pass is the atlas's
(3.2 ms; the other five lights' hard lookups, against no texel read at all, 0.08 ms). With decision 0478's experiment
26 (the blocker search halved: no faster), the soft filter's taps — eight under TAA, each a bilinear comparison of four
texels gathered by hand, on as many mips as it takes to find the filter's pages resident — are the lookup's 1.0-1.4 ms.

## Decision

MEASURED. The lookup's cost is its work, not its code's weight, and that work is the sized light's soft filter: a
lighter colour shader would not help, a cheaper filter would. Next: the filter's taps as hardware comparisons (a
comparison sampler's bilinear test, one instruction a tap, where a tap's four texels lie in one page) or fewer of them.

## Milestone 329: the filter's mips and taps (experiments 26 and 28)

Two more experiments in the soft filter: bit 26 (67108864) the filter on the blocker search's mip alone (its pages
resident: one mip, never the finer ones tried first — a blockier shadow, a diagnostic), bit 28 (268435456) under a
temporal filter every fourth tap (4 of 16) instead of every other. Lavapipe, `spot_vsm.gd --mode=vsm --soft=1 --taa=1
--view=lattice` at 480 × 270 after 40 frames: experiment 28 within 0.7 levels on average of the eight taps' picture,
26 the lattice's shadow in coarse blocks, as meant. The image regression suite with the release template: 71 of 71 as
their goldens (`gi_cover` within its known one level).

Job m329a (the RTX, the osteria inside at 1080p, milestone 329's build, runs 2 and 3 of three, the passes' timestamps):

| | the frame | the opaque pass | the transparent pass |
|---|---|---|---|
| through the atlas | 9.47-9.51 ms | 3.55-3.56 | 0.42 |
| through the local maps | 11.61-11.65 | 4.60-4.65 | 0.58 |
| the maps, experiment 26 (the filter on the search's mip alone) | 11.46-11.57 | 4.40-4.43 | 0.55-0.56 |
| the maps, experiment 28 (every fourth filter tap) | 11.32-11.51 | 4.37-4.42 | 0.54-0.55 |

Half the filter's taps take 0.2 ms of the soft path's 1.05, its finer mips 0.2, half the blocker search's taps under
0.1 (decision 0478): no part of the path's work, counted in taps or mips, is most of it. What is left is the path
itself — a pixel's setup, the search's sixteen reads before the filter can start, the filter's mips one after the
other — run by every pixel of the chandelier's room, and run by the whole of a warp when any of its pixels takes it.
Experiment 28's picture is within 0.7 levels of the eight taps' under TAA; 0.2 ms is not enough to give a quarter of the
filter's samples for.

Next, if the local maps' soft shadows are to become cheap: one soft lookup a 2 × 2 quad (shared by subgroup
operations, the penumbra being wider than a quad), or the sized light's shadow in a half-resolution mask before the
opaque pass — either changes the picture and needs its own record.


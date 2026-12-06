# 0481 — Where the local virtual maps' lookup spends the opaque pass's time (diagnostics)

Status: **MEASURED** (diagnostics: scene shader experiments 25 and 27 added; no change to the image) · Branch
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

Splitting the work (new experiments, job m328c): bit 25 (33554432) a sized light looked up as a point light (no blocker
search, no soft filter), bit 27 (134217728) the lookup lit after its setup (the map's fields read, the receiver placed,
its mip chosen: no texel read). Their pictures on lavapipe (`spot_vsm.gd --mode=vsm --soft=1 --view=lattice`):
experiment 25 the lattice's shadow hard, 27 none, as meant. Their times: job m328c, to be added.

## Decision

MEASURED. The lookup's cost is its work, not its code's weight: making the colour shader lighter would not help; making
the lookup do less would. Next: experiments 25 and 27 on the RTX (job m328c) — the sized light's search and filter
against the lookups' texel reads and their setup.

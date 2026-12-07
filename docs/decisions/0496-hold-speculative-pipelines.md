# 0496 — The surfaces' speculative pipeline compilations held back: rejected

Status: **REJECTED** (reverted; the code on branch `wip/m339`, 67c5286dd7) · Branch `fellow/geometry` · Tried as
`rendering/fellow/frame/hold_speculative_pipelines` · Check: `benchmarks/tools/lavapipe/first_frames.gd`,
`benchmarks/tools/lavapipe/many_materials.gd`

## Problem

Milestone 336 found a fresh GPU driver's first frame of the showcase waiting 85-94 s on the RTX: as a scene's surfaces
are set up, Godot asks for every surface's ubershader in every pass it could be drawn in (color with and without
separate specular and motion vectors, reflection probes, the depth passes, every kind of shadow map), all at high
priority, 668 compilations of about 3.2 s; the first frame's draws wait for their own behind them. Decision 0492 moved
the waited-for ones ahead of the queue (rejected: the frames after it worse). On lavapipe every start compiles every
pipeline anew (milestone 337: a small game's first picture 8-26 s), so a first start can be measured without a GPU.

## Change tried

The speculative compilations (`_mesh_compile_pipeline_for_surface()` for `PIPELINE_SOURCE_SURFACE`, the Forward+ and
Mobile renderers; not a loader's, which waits for its mesh's pipelines) held in each pipeline map and submitted as
many in flight as the worker threads: once a frame (`update()`), then — the second version — from each finishing one,
so that the threads stay busy while the render thread waits. A pipeline a draw asks for while held is submitted at
once, at high priority, ahead of the held ones; its turn skipped later. Exact in the regression suite's sense (the same
pipelines and draws; only the order of compilation).

## Measurements

lavapipe (2 vCPUs, 2 worker threads), `first_frames.gd`: from loading the scene, the time to its first frames drawn,
the shader cache warm (each pair below alternated).

| `games/swietliki` (everything near the camera) | first frame | 2nd | 10th | the render thread's waits |
|---|---|---|---|---|
| stock order | 10.2, 10.3 s (the build before: 8.7, 11.6 s) | 19.2-19.8 s | 27.1-27.8 s | 11, 8.6-9.3 s |
| held, once a frame | 15.8 s | 24.2 s | 31.8 s | 18, 15.0 s |
| held, chained from finishing ones | 16.6, 17.0 s | 23.4-25.6 s | 33.5-33.7 s | 18, 15.7-16.1 s |

| `many_materials.gd` (48 objects of distinct materials behind the camera, two in view) | first frame | 10th |
|---|---|---|
| stock order | 4.46 s | 7.92 s |
| held, chained | 4.74, 4.76 s | 7.96, 8.07 s |

A small scene draws most of what it sets up, and stock's order — every surface's pipelines queued as the scene loads,
in the order of its nodes — is what its first frame needs, compiled two at a time from the start. Held, the first
frame's draws ask for theirs one at a time as the list is recorded and wait for each (18 waits against 11): the other
thread compiles speculatively meanwhile, on pipelines the frame does not need yet. With only two objects in view of
48, the queue Godot builds was short enough (120 pipelines) that its order did not hold the first frame up either. The
showcase, where the hold would matter, does not run on the cloud's lavapipe (killed for memory).

## What next, if it is tried again

A draw list that finds a pipeline missing looks through the rest of the list first and asks for all it misses at once
(decision 0492's look-ahead), so that the frame's needs compile in parallel; measured on the RTX with a fresh driver
(`__GL_SHADER_DISK_CACHE_PATH`), where the showcase's queue is 668 long.

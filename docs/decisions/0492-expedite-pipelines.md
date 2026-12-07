# 0492 — The pipelines a frame waits for moved ahead of the queue: rejected, 3-7 % of a fresh driver's first frame

Status: **REJECTED** (no change kept) · Branch `fellow/geometry` · Code (reverted):
`core/object/worker_thread_pool.{h,cpp}` (`fellow_expedite_task()`), `renderer_rd/pipeline_hash_map_rd.h`
(`fellow_compile_urgent()`, an expedited wait), `forward_clustered/render_forward_clustered.cpp` (a list looked
through for its missing ubershaders before its first wait), `servers/rendering/fellow_settings.{h,cpp}`
(`frame/expedite_pipelines`) · Check: the exported showcase on the RTX with a fresh GPU driver cache (jobs m336j,
m336k)

## Problem

Decision 0493: on a GPU driver that has not cached the game's pipelines, the exported rooftops' demo draws its first
frame after 85-94 s; the render thread spends 76 s of it in the draw lists waiting for 26 ubershader pipelines, one
wait after another, while the worker threads compile 668 pipelines (3.2 s each) that Godot queued, at high priority
and in the order the scene's surfaces were set up, as the scene loaded.

## Change (tried)

`frame/expedite_pipelines`: a compilation the render thread waits for that has not started moved to the front of
the worker threads' queue (`WorkerThreadPool::fellow_expedite_task()`); and before a draw list's first wait for an
ubershader, the rest of the list looked through (recording nothing; in a parallel recording, the rest of each segment
after its first miss) and every ubershader it misses asked for at the front too, so that they compile together.

## Measurements

RTX, m336b's baked export with this change's release template, a new user folder and driver cache folder each run,
the demo's first 300 frames (jobs m336j, m336k):

| | on | off |
|---|---|---|
| the first frame | 82.8, 86.4 s | 89.1 s (earlier builds without it: 84.8-94.0 s) |
| the render thread's waits for pipelines in it | 20 waits, 56.4, 58.5 s | 27 waits, 71.1 s |
| the next 299 frames: p99; frames over 25 ms | 63.6, 34.8 ms; 23, 6 | 27.4 ms; 3 |
| draws waiting for their specialized pipelines instead (`debug/wait_pipelines`) | 125.3 s | 134.1 s |

The ubershaders the first frame needs, once ahead of the queue, still take most of a minute: each compiles alongside
two dozen others on a driver that has cached nothing, and compiling the first frame's pipelines is most of what the
minute is. The frames after the first were worse in both runs with it.

## Decision

REJECTED: a 3-7 % shorter first frame on a fresh driver, against a change to the worker pool, to how every pipeline
compilation is waited for, and to the draw lists, and worse frames after it. Reverted. What would shorten a first
start is compiling fewer pipelines before the first frame, or a first frame that does not wait for them (decision
0493's next steps).

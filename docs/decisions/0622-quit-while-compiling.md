# 0622 — quitting while pipelines compile

Status: **KEEP** (no setting: the frames are the same) · Branch `fellow/geometry` · Code:
`core/object/worker_thread_pool.cpp`, `main/main.cpp`, `servers/rendering/renderer_rd/pipeline_hash_map_rd.h`,
`servers/rendering/renderer_rd/shader_rd.{h,cpp}` · Check: `benchmarks/tools/quit_check/quit_check.py`; the exported
showcase on the RTX (jobs m468b-m468e).

## Problem

A player who quits during a game's first start, while its pipelines still compile, waited for all of them. With
decision 0500's `skip_uncompiled_draws` the game is playable within seconds and compiles for minutes, so this is a
common moment to quit. On the RTX the exported showcase, told to quit after 35 s, took about 110 s to end — and in
5 of 13 runs it never ended: no window, a process left in the task manager.

There were two causes.

* **Everything queued was compiled first.** Freeing a material's shader waits for that shader's pipelines, and freeing
  a shader compiled its missing variants before throwing them away. The materials are freed one by one, so the main
  thread waited for each queued pipeline in turn, though nothing would be drawn again.
* **Godot's worker thread pool could wait for ever.** Before the scripting languages shut down,
  `WorkerThreadPool::exit_languages_threads()` wakes each worker once and waits until every one has reported itself
  idle. A worker reports only if both task queues are empty when it wakes. One that found low-priority tasks waiting
  (their number at once is limited, so it could not take one) went back to sleep, and nothing woke it when the queue
  emptied. The main thread waited for its report for ever. Pipelines compile as low-priority tasks. This is stock
  Godot 4.7.2: twelve low-priority `WorkerThreadPool` tasks and `get_tree().quit()` hang it every time, without a
  renderer.

Three minidumps of the hung showcase show the same: every worker asleep in `_thread_function()`, the main thread in
the pool's shutdown.

## Change

* **The pool.** The first worker to find both queues empty wakes those that have not reported yet.
* **`Fellow::quitting`**, set in `Main::iteration()` once the last frame is drawn. From then on:
  * a pipeline whose task has not started is not compiled, and held ones (decision 0500) are not submitted;
  * a shader variant no task has started is not compiled when its shader is freed;
  * those under way finish: a driver's compilation cannot be stopped.
* **A frame drawn after that is still right.** A script can draw as the tree is left (`RenderingServer.force_draw()`, a
  last screenshot). A draw that waits for its pipeline then makes it itself.

What was left out is compiled at the next start. Before, the player waited for it at the exit.

## Measurements

The exported showcase on the RTX 5070 Ti Laptop at 1920x1080, each start cold (an empty user folder and an empty NVIDIA
cache), decision 0500's option on, told to quit 35 s after its scene began to load, hundreds of pipelines still queued:

| | runs | never ended | start to end of the others |
|---|---:|---:|---:|
| before | 13 | 5 | 109-114 s |
| **after** (m468d2-m468f) | 35 | **0** | **43-49 s** |

After, the process ends 4.5-9.8 s after the game's last print: the driver finishes the pipelines under way.

`quit_check.py`, the seconds from the game's last print to the process's end:

| | before | after |
|---|---:|---:|
| twelve low-priority tasks queued, no renderer (cloud) | never, 5 of 5 | 1.4 s |
| 24 materials compiling (lavapipe, two processor cores) | 95-108 s | 5 s |
| twelve low-priority tasks queued, no renderer (RTX) | never, 2 of 2 | 1.3-1.4 s |
| 24 materials compiling (RTX) | never, 2 of 2 | 10.3-10.9 s |

"Never" is not within the check's 60 s (15 s in the cloud). The check's third case draws a frame while the tree is
left, three materials' pipelines not compiled yet: the materials are in the picture, on lavapipe and on the RTX.

The regression suite with the release template: 339 of 340 scenes identical; `gi_cover` 1 level off on 0.08 % of its
pixels, SDFGI's known variation. Its second half ran on a build that also had decision 0624's change.

## Decision

Keep. Nothing drawn changes, and a game must be able to end. The pool's part belongs in Godot itself.

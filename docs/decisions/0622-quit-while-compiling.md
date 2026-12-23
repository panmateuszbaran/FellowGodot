# 0622 — quitting while pipelines compile

Status: **KEEP** (no setting: the frames are the same) · Branch `fellow/geometry` · Code:
`core/object/worker_thread_pool.cpp`, `main/main.cpp`, `servers/rendering/renderer_rd/pipeline_hash_map_rd.h`,
`servers/rendering/renderer_rd/shader_rd.{h,cpp}` · Check: `benchmarks/tools/quit_check/quit_check.py`; the exported
showcase on the RTX (jobs m468b-m468d2).

## Problem

A player who quits during a game's first start, while its pipelines still compile, waited for all of them. With
decision 0500's `skip_uncompiled_draws` the game is playable within seconds and compiles for minutes, so this is a
common moment to quit. On the RTX the exported showcase, told to quit after 35 s, took about 110 s to end — and in
@HANGS@ it never ended: no frame, a process left in the task manager.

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

Four minidumps of the hung showcase show the same: every worker asleep in `_thread_function()`, the main thread in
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


# 0500 — A first start that answers: draws whose pipeline is not compiled left out

Status: **KEEP as an option** (`rendering/fellow/frame/skip_uncompiled_draws`, off: as stock) · Branch `fellow/geometry` ·
Code: `servers/rendering/renderer_rd/pipeline_hash_map_rd.h` (the held queue, `fellow_compile_soon()`,
`fellow_submit_held()`, the counts), `forward_clustered/render_forward_clustered.{h,cpp}` (`_render_list_template()`,
`_mesh_compile_pipeline_for_surface()`, `update()`), `servers/rendering/fellow_settings.cpp` · Check: the RTX laptop,
the showcase exported with Godot's shader baker, cold (jobs m343a-m343e); `benchmarks/tools/lavapipe/first_frames.gd`;
the image regression suite

## Problem

Milestone 336 measured a player's first start of the exported showcase on a GPU driver that has not cached its
pipelines: the first frame after 85-103 s of a frozen window. As a scene's surfaces are set up Godot asks for every
surface's ubershader in every pass it could be drawn in — about 570 compilations, each several seconds in NVIDIA's
compiler when nothing is cached — all at high priority; the first frame's draws wait for their own behind them.
Decision 0492 moved the waited-for ones ahead (rejected: the frames after it worse), decision 0496 held the speculative
ones back (rejected on lavapipe: a frame's draws then waited for theirs one at a time). Milestone 336's experiment
(draws that skip a missing ubershader, the speculative ones at low priority) reached a first frame of 26 s.

## Change

`frame/skip_uncompiled_draws` (Forward+; at least four worker threads):

* A 3D draw whose pipeline is not compiled — not even its ubershader — is left out of the frame, not waited for (the
  object appears when it is). The opaque colour pass marks the surface, and the depth pre-pass leaves out what the
  colour pass left out (depth without colour would be a hole: the colour pass tests for equal depth). Not while Movie
  Maker writes or `debug/wait_pipelines` asks for frames independent of the compile threads (decision 0072).
* The ubershaders Godot asks for as surfaces are set up (`PIPELINE_SOURCE_SURFACE`, not a loader that waits for its
  mesh's) are held in a queue per pipeline map, and the pipelines draws were left out without are queued ahead of
  them. Both are submitted a few at a time, once a frame and as each finishes: the draws' at high priority, up to half
  the worker threads, and the held ones at the pool's low priority, up to its low-priority threads (30 % of them by
  Godot's default). The rest of the pool stays free for what a frame does wait for: the physics step's tasks, the 2D
  renderer's pipelines, shader variants.
* `RenderingServer.fellow_get_stats()`: `pipelines_compiling` (queued or running, every renderer's) and
  `pipelines_held` (held or queued by draws) — what a loading screen waits for — and `pipeline_skipped_draws`.

## Measurements

**The RTX, a first start**: the showcase exported with the baker (job m343b's export, the release template of each
version copied over it), a new APPDATA (Godot's shader and pipeline caches) and a new NVIDIA driver cache folder for
every run; `first_frames.gd` from loading the rooftops until nothing is left out and nothing compiles:

| | the first frame | frames under 100 ms from | nothing left out from | everything compiled |
|---|---|---|---|---|
| stock (jobs m343b, m343d) | 95.4, 102.6, 93.3, 130.7 s | 97.1, 104.4, 95.0, 132.7 s | (the first frame) | 110, 119, 110, 148 s |
| the held ones fed at high priority, one fewer in flight than the threads (m343b) | 25.9, 27.2, 27.9 s | 84.4, 89.8, 90.7 s | 95.0, 100.3, 99.5 s | 111, 117, 117 s |
| **this decision** (m343d) | **23.7, 42.4, 26.4 s** | **24.5, 43.3, 27.2 s** | 93.8, 127.0, 98.3 s | 203, 240, 195 s |

* With the held queue at high priority every worker thread compiled scene pipelines, and frames 2 and 3 took 12-34 s
  each: the hitch sampler (job m343c, with the template's linker map) found the main thread in
  `GodotPhysicsServer3D::step`, waiting for its worker tasks behind them. With half the threads for the draws' and the
  low-priority share for the held, the run with the sampler had no step over 34 ms after the 15th frame, through
  three minutes and 400 compilations.
* The first frame's own 20-40 s: 65 % the render thread compiling shader variants from GLSL (`ShaderRD::_compile_variant`
  under SDFGI's region render) for materials made at run time, which the baker cannot see (the people's, milestone 336).
* Everything compiles later (195-240 s against 110-148 s): the held ones have the low-priority threads only.
* **A second start** (job m343e, the caches those runs left): stock's first frame 3.45, 3.38 s; with the setting 3.05,
  3.33 s with 3,923 and 3,385 draws left out of it, nothing left out from the 2nd or 4th frame (3.37, 3.97 s). A warm
  start gains nothing and shows its first frames incomplete: the setting is for a game that puts a loading screen up
  until `pipelines_compiling` and `pipelines_held` are 0.
* **lavapipe** (2 vCPUs, Świetliki, the first start of every run): the first frame 8.0-9.2 s as stock; the held queue fed
  at high priority with one in flight 2.1 s (the picture complete at 37 s); this decision's split 17.4 s (complete 57 s)
  — two threads leave none free, so the setting does nothing with fewer than four.
* The image regression suite with the editor build and the release template (the setting off): 71 of 71 as their
  goldens (`gi_cover` within its known one level), the template's pictures as the editor's.

## Decision

KEEP as an option, off by default (the frames are stock's). On a GPU without the game's pipelines cached, a window that
answers after 24-43 s instead of 93-131 s, behind a loading screen that waits for the counts; the showcase does not turn
it on yet (it has no loading screen, and a warm start would show its first frame incomplete).

## Rejected

* The speculative ubershaders at low priority without a queue (milestone 336's experiment): an in-view pipeline already
  queued at low priority could not be moved ahead (lavapipe: the picture complete at 55 s against 9 s).
* The held queue at high priority, one fewer in flight than the worker threads: the physics step waited 12-34 s a frame.

## Next

1. A loading screen: the counts shown while frames answer, in the showcase and in the prototyping kit.
2. The first frame's own seconds: the materials made at run time compiled from GLSL on the render thread — made
   bakeable, or their variants compiled on worker threads with their surfaces left out meanwhile.
3. The Mobile renderer.

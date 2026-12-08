# 0508 — Draws whose pipeline is not compiled left out, on the Mobile renderer too

Status: **KEEP as an option** (`rendering/fellow/frame/skip_uncompiled_draws`, off: as stock) · Branch
`fellow/geometry` · Code: `forward_mobile/render_forward_mobile.cpp` (`update()`, `_render_list_template()`,
`_mesh_compile_pipeline_for_surface()`); decision 0500's queue in `pipeline_hash_map_rd.h` unchanged · Check:
`benchmarks/tools/lavapipe/first_frames.gd` on lavapipe (Świetliki on the Mobile renderer, four worker threads), a
static scene's frames compared once everything is compiled, the image regression suite

## Problem

Decision 0500 made a first start answer on Forward+: a draw whose pipeline — not even its ubershader — is compiled is
left out of the frame instead of waited for, and the ubershaders Godot asks for as a scene is set up are held and fed a
few at a time. The Mobile renderer — Android's, and the one a game made for phones runs on the desktop too — waited as
stock does: the first frame after every surface's ubershader, on a driver compiling for the first time.

## Change

The same in the Mobile renderer's draws: its loop asks for the specialized pipeline, then the ubershader; with the
setting the ubershader is not waited for — if it is not compiled the draw is left out and its compilation asked for at
high priority, ahead of the held ones (`fellow_compile_soon()`). An ubershader that failed to compile (in the map,
invalid) is not left out: stock's path then waits for the specialized pipeline, as before. The ubershaders asked for as
surfaces are set up are held (`fellow_hold_pipeline()`), and `update()` feeds the Mobile scene shader's queue as
Forward+'s feeds its own: the draws' up to half the worker threads, the held at low priority. The Mobile renderer has no
depth pre-pass to keep in step. The same conditions as on Forward+: at least four worker threads, not while Movie
Maker writes or `debug/wait_pipelines` is on.

## Measurements

lavapipe (2 vCPUs, `threading/worker_pool/max_threads` 4, so on two cores the four threads share them), Świetliki on
the Mobile renderer at 1280 × 720, its pipelines compiled from nothing every run (lavapipe keeps none), until a frame
leaves nothing out with nothing compiling:

| | the first frame | nothing left out from |
|---|---|---|
| as before | 4.87, 2.11 s | (the first frame) |
| **left out** | **0.31, 0.34 s** | 15.07, 12.08 s |

* 858 and 629 draws left out of the frames before the picture was complete; 2 waits for a pipeline instead of 5 and 4
  (0.0 s against 2.9 and 1.8 s).
* As on Forward+ on lavapipe, the picture completes later: the held compilations have the low-priority share of a pool
  that, here, runs on the two cores drawing too. It is for a game with a loading screen (decision 0500), on a GPU.
* A static scene (sixteen omni lights, 300 boxes) on Mobile: the second frame with nothing drawn but the background
  (1,878 draws left out over the first frames), the sixtieth identical, pixel for pixel, to the run without the
  setting.

## Checks

* The image regression suite with the editor build and the release template (the setting off): 71 of 71 as their goldens (`gi_cover` within its known one level), the template's pictures as the editor's.
* The suite has no Mobile renderer group: nine of its scenes (lights, shadows, materials, instances, the positional
  cache, soft lights, spot shadows, interiors, terrain) rendered on Mobile with decision 0507 on and off — identical,
  each of them (decision 0507 is on by default there too).
* The setting off, the Mobile renderer's path is stock's: the skip's conditions are all false, `update()`'s feeding of
  an empty queue returns at once.

## Decision

KEEP as an option, off by default, as decision 0500.

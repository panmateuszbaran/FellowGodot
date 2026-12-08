# FellowEngine — milestone 343 report (a first start that answers)

Status: **FINAL** (2026-12-08). Branch `fellow/geometry`. Decision 0500 (option, off). The RTX 5070 Ti laptop (jobs
m343a-m343e: the showcase from a cold start, exported with Godot's shader baker); lavapipe in the cloud container
(2 vCPUs).

## What

Milestone 336 found a player's first start of the exported showcase frozen for 85-103 s before its first frame: on a
GPU driver without the game's pipelines cached, Godot asks for every surface's ubershader in every pass it could be
drawn in (about 570 compilations, seconds each in NVIDIA's compiler) at high priority as the scene is set up, and the
first frame's draws wait for their own behind them.

`rendering/fellow/frame/skip_uncompiled_draws` (Forward+, at least four worker threads): a 3D draw whose pipeline is
not compiled, not even its ubershader, is left out of the frame — the object appears when it is — and the depth
pre-pass leaves out what the colour pass left out. The speculative ubershaders are held and submitted a few at a time,
the ones draws were left out without first: those at high priority up to half the worker threads, the held at the
pool's low priority. `RenderingServer.fellow_get_stats()` gains `pipelines_compiling` and `pipelines_held` for a loading
screen, and `pipeline_skipped_draws`.

## Measured

The exported showcase, every run cold (a new APPDATA and a new NVIDIA driver cache folder), from loading the rooftops:

| | the first frame | frames under 100 ms from | nothing left out from |
|---|---|---|---|
| stock | 95.4, 102.6, 93.3, 130.7 s | 97.1, 104.4, 95.0, 132.7 s | the first frame |
| the held queue at high priority, one fewer in flight than the threads | 25.9, 27.2, 27.9 s | 84.4, 89.8, 90.7 s | 95.0, 100.3, 99.5 s |
| **decision 0500** | **23.7, 42.4, 26.4 s** | **24.5, 43.3, 27.2 s** | 93.8, 127.0, 98.3 s |

* The way there: the first version (job m343b) fed the held compilations at high priority and frames 2 and 3 still
  took 12-34 s each. The hitch sampler with the template's linker map (job m343c) found the main thread in Godot's
  physics step, waiting for its worker tasks behind every thread's pipeline compilation. Splitting the pool — the
  draws' at high priority up to half the threads, the held at low priority — left no step over 34 ms after the 15th
  frame through three minutes of compiling (job m343d).
* The first frame's own 20-40 s: 65 % the render thread compiling shader variants from GLSL for materials made at
  run time (the people's), which the baker cannot see.
* Everything compiles later (195-240 s against 110-148 s): the held ones get the low-priority threads.
* A second start (job m343e): stock's first frame 3.45, 3.38 s; with the setting 3.05, 3.33 s but 3,400-3,900 draws left
  out, complete 1-3 frames later. So it is an option for games with a loading screen, and the showcase leaves it off.
* lavapipe (two threads): no thread can be kept free (Świetliki's first frame 8.7 → 17.4 s with this split), so the
  setting does nothing with fewer than four worker threads.

## Checks

* The image regression suite with the editor build and the release template (the setting off): 71 of 71 as their
  goldens (`gi_cover` within its known one level), the template's pictures as the editor's.

## Next

1. A loading screen showing the counts while the frames answer: in the showcase and in the prototyping kit.
2. The first frame's own seconds: the runtime-made materials' shaders compiled from GLSL on the render thread — made
   bakeable, or their variants made on worker threads with their surfaces left out meanwhile.
3. The Mobile renderer; and sharing a prototype as a link (a web export: its template needs a container with
   Emscripten, which the cloud machine lacks).

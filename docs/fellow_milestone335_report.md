# FellowEngine — milestone 335 report (no frame held up for new buffer memory)

Status: **FINAL** (2026-12-07). Branch `fellow/geometry`. Decision 0490. On the RTX through the night (jobs m335a-m335d,
m336a), the checks on lavapipe.

Milestone 334 left one long frame in every run of the rooftops' demo: the reference camera's switch, 85-157 ms, and a
smaller one at the start of the establish shot, 34-68 ms. `FELLOW_LOG_ALLOCATIONS` (milestone 334) found both, and they
were one cause:

* **What happened.** Godot's dynamic persistent buffers — written by the CPU every frame and read by the GPU: the
  render lists' instance data, the canvas's, uniform rings — live in host-visible device memory (resizable BAR on the
  RTX). The memory allocator makes their blocks as they are needed, each twice the last: 32 and 64 MiB at startup,
  128 MiB when the shadow list's ring was made again at a larger size in the establish shot, 256 MiB at the reference
  camera's switch, when every shadow cache rebuilt for the new view mapped the shadow list anew and Godot's ring went
  from 4 buffers of 11 MiB to 20.
* **What it cost.** `vkAllocateMemory` returned in under a millisecond; two frames later the present held up, about in
  proportion to the block (128 MiB 25-55 ms, 256 MiB 80-145 ms). A 400 MiB buffer of that memory made and freed by a
  script during the demo, never used by the GPU (job m335d), held a frame up 129-143 ms: making the memory is the cost,
  on Windows' NVIDIA driver, whatever uses it.
* **Decision 0490** (`frame/dynamic_buffer_reserve_mb`, an option; the showcase 512 MiB): those buffers in a pool of
  64 MiB blocks, as many made at startup as the setting asks, the pool growing a block at a time beyond them. Job m336a,
  the demo with 512 MiB against without: no such memory made after startup; the first 700 frames' longest frame
  93-105 → 24 ms, the whole demo's 96-157 → 25-27 ms, frames over 33 ms 2-3 → 0 a run; the medians and the video
  memory the same; the first frame 165 ms longer (the reserve made there).

## The demo since milestone 332

The RTX (an RTX 5070 Ti Laptop GPU), the rooftops' demo at 1080p with warm caches, the whole demo (about 8000 frames):

| | milestone 332 (job m333p, before) | milestone 333 (m333p, after) | milestone 335 (m336a, 512 MiB) |
|---|---|---|---|
| p99.9 | 29-31 ms | 22-23 | 21.1-21.6 |
| frames over 25 ms | 14-16 | 3-4 | 0-2 |
| the longest frame | (the reference camera's switch) 85-130 ms | 85-130 | 25-27 |
| the first frame | 1.6 s | 1.6 s | 0.53-0.78 s (milestone 334; the reserve 0.17 s of it) |

## Checks

* RTX: jobs m335a (the allocation log), m335c (`cpu/instance_buffer_memory` 0, 1, 2 at the switch), m335d (a reserve
  made and freed during the demo), m336a (the decision's measurements).
* Lavapipe: ten of the regression suite's scenes with 512 MiB (the pool made, the dynamic buffers in it) as their
  goldens, bit for bit; the suite with the release template (the setting off): 71 of 71 as their goldens (`gi_cover`
  within its known one level).

## Next

1. The first frame (0.53-0.78 s with the reserve): the virtual shadow maps' shader group enabled while the workers
   create variants (milestone 334), and now the reserve's blocks.
2. A player's first run (measured during milestone 336, jobs m336b-m336h): an export with Godot's shader baker draws
   its first frame after 2.4 s where the GPU driver has the game's pipelines cached (7.8 s without the baker), but
   after 85-94 s on a driver that never saw them — the render thread waiting for the first frame's ubershader
   pipelines behind Godot's precompilation of every surface's.
3. Autotune in the showcase again, once its evaluations after a cut no longer draw with the ubershader.
4. The shadow passes' instance data: each rebuilt shadow cache maps the shadow list anew, and Godot's ring keeps a
   buffer of 11 MiB for each (220 MiB at the demo's peak). Appending them to one mapping would hold the same data in
   one or two buffers.

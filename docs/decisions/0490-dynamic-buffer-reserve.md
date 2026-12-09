# 0490 — The dynamic buffers' device memory made at startup: no frame holds up for a new block

Status: **KEEP (option; the showcase 512 MiB until milestone 354, when decision 0511 removed the switch's hitch without it)** (`rendering/fellow/frame/dynamic_buffer_reserve_mb`, 0: stock; the same
frames) · Branch `fellow/geometry` · Code: `drivers/vulkan/rendering_device_driver_vulkan.{h,cpp}`
(`_fellow_dynamic_pool()`, `buffer_create()`), `servers/rendering/fellow_settings.{h,cpp}` · Check: the rooftops'
demo on the RTX with the allocation log (jobs m335a-m335d, m336a); the regression suite

## Problem

Milestone 334's next step: the rooftops' demo's reference camera's switch, one frame of 85-157 ms in every run, and a
frame of 34-68 ms at the start of the establish shot. `FELLOW_LOG_ALLOCATIONS` (milestone 334: each device memory
allocation, each buffer of 4 MiB or more and each buffer added to one of Godot's rings of mapped buffers, with its
frame) named them:

* Godot's dynamic persistent buffers (`BUFFER_CREATION_DYNAMIC_PERSISTENT_BIT`: the render lists' instance data, the
  canvas's, uniform rings — mapped once and written by the CPU every frame) live in host-visible device memory (memory
  type 4 on the RTX, resizable BAR). The memory allocator (VMA) makes their blocks as they are needed, doubling:
  32 and 64 MiB at startup, 128 MiB at frame 62 (the shadow pass's instance ring made again at 5.5 MiB a buffer as the
  establish shot fills in), 256 MiB at the reference camera's switch (the ring 4 → 20 buffers: the shadow caches
  rebuilt for the new view each map the list anew in one frame, and the ring is kept).
* `vkAllocateMemory` itself returns in under 1 ms; two frames later the present holds up, about in proportion to the
  block: 128 MiB 25-55 ms over the frame, 256 MiB 80-145 ms. Job m335d made a 400 MiB buffer of that memory at frame
  120 and freed it two frames later, never used by the GPU: a frame of 129-143 ms, then 49-55 ms for the free. Making
  host-visible device memory on Windows' NVIDIA driver costs the frames after it, whatever uses it. No mapping took
  1 ms or more (the log's new line).
* Making the ring's buffers in system memory instead (decision 0021's `cpu/instance_buffer_memory`, job m335c) shortens
  the switch to 37-82 ms, but decision 0021 measured it 2.5-3.4 % slower on the GPU elsewhere.

## Change

`frame/dynamic_buffer_reserve_mb` (Vulkan, read at startup; 0, stock): Godot's dynamic persistent buffers of more than
4 KiB and up to 64 MiB are made in a pool of the memory allocator whose blocks are 64 MiB, with as many blocks as the
setting asks made with the first of them — at startup, where the first frame waits anyway. When the pool is full, it
grows a 64 MiB block at a time (a smaller hold-up than the allocator's 128 and 256 MiB blocks); a buffer larger than a
block, or one the pool cannot take, is made as before. The buffers, their memory type and their contents are the
same. `FELLOW_LOG_ALLOCATIONS` prints the pool's blocks as they are made, and now each mapping of 1 ms or more.

The showcase sets 512 MiB: the allocator held the demo's dynamic buffers in 480 MiB of blocks (32, 64, 128 and
256; the shadow ring alone 20 buffers of 11 MiB at its peak); the pool holds them in its eight blocks, and the demo's
video memory at its peak is the same.

## Measurements

RTX (an RTX 5070 Ti Laptop GPU), the rooftops' demo at 1080p, job m336a (milestone 334's engine with this change), the
reserve 0 and 512 MiB alternating, after a warm-up run: three times the first 700 frames (the establish shot and the
reference camera's switch), then the whole demo twice each.

| | 0 (stock) | 512 MiB |
|---|---|---|
| host-visible device memory made after the first frame | 128 MiB at frame 62, 256 MiB at the switch, every run | none |
| the first 700 frames: the longest frame | 105.3, 95.5, 92.9 ms | 23.6, 23.8, 23.9 |
| the first 700 frames: frames over 25 ms; over 33.3 ms | 4, 4, 4; 2, 3, 2 | 0, 0, 0; 0, 0, 0 |
| the first 700 frames: median frame; median GPU | 11.78-11.86; 10.59-10.72 ms | 11.97-12.13; 10.50-10.63 |
| the first frame (startup to the first frame drawn) | 368, 374, 397 ms | 532, 559, 532 |
| the whole demo (7600-8000 frames): the longest frame | 95.8, 157.4 ms | 26.7, 24.8 |
| the whole demo: p99.9; frames over 25 ms; over 33.3 ms | 27.7, 22.5 ms; 11, 4; 2, 3 | 21.6, 21.1; 2, 0; 0, 0 |
| the whole demo: median frame; median GPU | 10.12, 9.57; 8.84, 7.99 ms | 9.70, 9.83; 8.17, 8.01 |
| video memory at its peak | 2449-2450 MB | 2450-2463 |

The hold-ups are gone; what they cost is paid at startup instead (the first frame 165 ms longer: 512 MiB of that
memory made there). The frames between are the same.

Lavapipe: ten of the regression suite's scenes (lights, shadows, instances, crowd, stress, spot shadows, geometry,
hair, fire, interiors) with 512 MiB — the pool made with 8 blocks and the dynamic buffers in it — as their goldens, bit
for bit. The image regression suite with the release template (the setting off): 71 of 71 as their goldens
(`gi_cover` within its known one level), the release template as the editor build.

## Decision

KEEP, an option (0 by default: a project's peak of dynamic buffers is its own, 512 MiB is more than a small game
uses, and the startup pays for it); the showcase sets 512. A project whose play holds up once at a camera's switch or
a crowd's arrival can find whether it is this with `FELLOW_LOG_ALLOCATIONS=1` (a "memory type" of the dynamic buffers
made after startup) and set the reserve to its peak.

## Rejected or not tried

* Making a block ahead with a buffer made and freed during the warm-up (job m335d, `demo_perf.gd --reserve_mb`): a
  buffer that large is a dedicated allocation, freed with it; the hold-up only moved.
* Fewer mappings of the shadow list in a frame (each rebuilt shadow cache appending to one mapping): the cause of the
  ring's growth, but a change to how stock's shadow passes share their instance data; the reserve covers it, and any
  other growth of those buffers.

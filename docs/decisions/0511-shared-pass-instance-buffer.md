# 0511 — A frame's heightfields and SDFGI regions in the shadows' mapping of the instance buffer

Status: **KEEP** (`rendering/fellow/cpu/shared_pass_instance_buffer`, on) · Branch `fellow/geometry` · Code:
`forward_clustered/render_forward_clustered.{h,cpp}` (`_fellow_secondary_fill()`, `_fellow_secondary_can_go_on()`,
`_fellow_secondary_record()`, `_render_particle_collider_heightfield()`, `_render_sdfgi()`),
`forward_mobile/render_forward_mobile.{h,cpp}` (the same for its heightfields), `servers/rendering/fellow_settings.{h,cpp}`
· Check: `benchmarks/tools/lavapipe/heightfields.gd` on lavapipe (Forward+ and Mobile, `FELLOW_LOG_ALLOCATIONS`, the
pictures compared); the rooftops' demo on the RTX (jobs m354b, m354d, m354e, m354f); the image regression suite

## Problem

Decision 0507 (milestone 350) put a frame's shadow cycles in one mapping of the secondary list's instance buffer, after
milestone 335 had found the rooftops' reference switch growing Godot's ring of mapped instance buffers from 4 buffers to
20 in one frame and holding up the present for a new block of host-visible memory (85-157 ms) — taken then for the
shadow caches rebuilt for the new view. On the RTX (job m354b) the switch was as before with 0507 on: without decision
0490's reserve, 121-176 ms, 16 new buffers of the ring in its frame, with or without 0507.

A diagnostic build (job m354d: each new mapping of the secondary list logged with the pass that asked for it) found
what fills that frame: the showcase's particle colliders' heightfields (`GPUParticlesCollisionHeightField3D`, following
the camera), each updated at the cut and each filling the secondary list from element 0 — sixteen of them, a new
mapping and so a new buffer of the ring each — then an SDFGI region and the frame's shadow cycle. Godot's
`_render_particle_collider_heightfield()` and `_render_sdfgi()` start the list again as the shadow cycles did before
0507; the ring keeps every buffer it grows to.

## Change

`cpu/shared_pass_instance_buffer` (on): a heightfield's pass, or an SDFGI region's, after another pass of the same frame
that used the secondary list — a shadow cycle, another heightfield or region — with the list as that pass left it (its
size and the ring's index recorded by every such pass) goes on after its elements: the list filled in append, its own
range sorted, its instance data written from its first element into the same mapping, its draws from that element (the
shadow passes' element offset). Otherwise stock's path, from element 0. The check is 0507's, now shared
(`_fellow_secondary_can_go_on()`); the passes record where they left the list only with the setting on, so with it off
a shadow cycle after a heightfield starts the list again as before. Forward+ (heightfields and SDFGI regions) and
Mobile (heightfields; it has no SDFGI).

## Measurements

lavapipe, `heightfields.gd` at 320 × 180, 30 fixed frames a second, 12 frames: sixteen heightfields updated every frame
over 24 blocks, four omni lights with cube shadows, a shadowed sun, SDFGI (Forward+), 512 particles colliding:

| | the secondary list's ring | passes gone on | the 12th frame |
|---|---|---|---|
| Forward+, off | 21 buffers | 0 (shadow cycles 44) | |
| Forward+, **on** | **1** | 169 (shadow cycles 55) | identical, pixel for pixel |
| Mobile, off | 17 | 0 (44) | |
| Mobile, **on** | **1** | 165 (55) | identical |

The RTX 5070 Ti laptop, the rooftops' demo at 1080p (release template, job m354e), off, on, on, off:

* The first 700 frames without the reserve (decision 0490's 0), with the allocation log: the ring 27 buffers → **1**,
  14 of them added at the reference switch → **none**; the switch's worst frame **152.8, 148.5 ms → 27.3, 26.7 ms**;
  the device memory allocated during the demo 13 blocks, 2592 MiB → 10, 2144 MiB.
* The whole demo with the showcase's reserve (512 MiB): GPU median 9.56, 9.57 → 9.14, 9.25 ms, the render thread's CPU
  median 2.99, 3.61 → 3.26, 3.38 ms, the wall time's p99 18.11, 17.97 → 17.45, 17.70 ms, the worst frame 28.7, 26.5 →
  27.0, 26.7 ms: the same within the runs' drift.
* Without decision 0490's reserve the showcase no longer needs it (job m354f, the whole demo with this decision on,
  the reserve 0, 512, 512, 0, the allocation log): the worst frame 29.7, 29.9 ms without it against 28.5, 29.3 ms with
  it; the establish shot's 24.2, 27.2 against 24.7, 21.6 ms; the reference switch's 28.2, 28.0 against 25.9, 26.7 ms;
  no frame over 30 ms in any of the four; the device memory allocated during the demo 2144 MiB in 10 blocks against
  2624 MiB in 17. The showcase's reserve back to 0 (stock): 480 MiB of device memory, and the 165 ms its first frame
  paid for the blocks.

## Checks

* The image regression suite with the editor build and the release template (the setting on): 71 of 71 as their goldens (`gi_cover` within its known one level), the template's pictures as the editor's (`gi_cover`'s one level in one group).
* With the setting off the passes take stock's path and record nothing; a shadow cycle after them starts the list
  again, as before.

## Decision

KEEP, on: the same pictures; the reference switch's hitch gone without the reserve, which the showcase drops
(`showcase/project.godot`: `frame/dynamic_buffer_reserve_mb` no longer set). Decision 0490 stays an option.

## Rejected / not done

* **0507's own measurement as the cause**: decision 0507 was right about the shadow cycles (sixteen omni lights: 17
  buffers → 1) but not about the showcase's switch, which it did not change; the diagnostic, not the shadow caches'
  likeliness, found the heightfields. 0507 stays on (its frames are fewer buffers too).
* **Every pass of the secondary list** (`_render_material()`, `_render_uv2()`: the editor's material previews and
  lightmap baking): not in a game's frame; left as stock.

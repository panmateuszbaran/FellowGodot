# 0507 — A frame's shadow cycles in one mapping of the instance buffer

Status: **KEEP** (`rendering/fellow/cpu/shared_shadow_instance_buffer`, on) · Branch `fellow/geometry` · Code:
`forward_clustered/render_forward_clustered.{h,cpp}` and `forward_mobile/render_forward_mobile.{h,cpp}`
(`_render_shadow_begin()`, `_render_shadow_end()`), `servers/rendering/fellow_settings.{h,cpp}` · Check: a scene of
sixteen omni lights with cube shadows on lavapipe (Forward+ and Mobile, with the instance buffer growing in the frame
and not), `FELLOW_LOG_ALLOCATIONS`, the pictures compared; the image regression suite

## Problem

Milestone 335 found the rooftops' demo's longest frame in a new block of host-visible device memory: at the reference
camera's switch every shadow cache rebuilt for the new view, and Godot's ring of mapped instance buffers for the shadow
passes went from 4 buffers of 11 MiB to 20. Decision 0490 made that memory ahead of time (an option, the showcase's
512 MiB); its record left the cause: each time a shadow cycle maps the list anew, the ring takes its next buffer.

A cycle is `_render_shadow_begin()` … `_render_shadow_end()`. The cascades, spot lights, atlas omni lights and virtual
maps share the frame's main cycle; each omni light with cube shadows is a cycle of its own, rendered before it (its six
faces are copied into the atlas at once). Each cycle cleared the secondary list and filled it from element 0, and
`MultiUmaBuffer::prepare_for_map(false)` in a frame that has mapped the buffer already moves to the ring's next buffer —
the earlier cycles' draws read the one before — and makes one if the ring has none: a frame drawing N cube shadows grows
the ring to N + 1 buffers, each the size of the largest list, kept until the buffer has to grow again. Every first
frame does it, as does a cut or anything moving many omni lights at once.

## Change

`cpu/shared_shadow_instance_buffer` (on; Forward+ and Mobile): a cycle that begins in the frame the last one ended in,
the secondary list as that cycle left it (its size, the ring's buffer, a mapping), goes on after its elements instead
of clearing the list: its passes' elements and instance data follow the earlier cycles' in the same mapping
(`_fill_instance_data()` and the batched shadow lists already append from the list's end), so nothing is mapped anew. A
cycle after anything else that used the list (SDFGI's regions, a material's render), in another frame, or after a cycle
that left it empty starts again as before. If the buffer must grow in the middle, Godot's own path does what it did
within a cycle: a larger buffer, every element from 0 written into it (the earlier cycles' draws keep the old one,
whose freeing waits for the frame).

The draws read the same instance data at other indices: the pictures are the same.

## Measurements

Lavapipe, 640 × 360: a floor, boxes, sixteen omni lights with cube shadows and a sun with shadows; every shadow drawn in
the first frame and again in the fourth (the lights moved); `FELLOW_LOG_ALLOCATIONS` and the renderer's buffer memory
(`RENDERING_INFO_BUFFER_MEM_USED`) at the sixth frame:

| | the secondary list's ring buffers made | their sizes | buffer memory |
|---|---|---|---|
| Forward+, 300 boxes: as before | 17 | 0.69 MiB | 20.2 MB |
| **one mapping** | **1** | 0.69 MiB | **9.2 MB** |
| Forward+, 3,000 boxes (the buffer grows in the frame): as before | 34 | 0.69, 1.38 MiB | 34.3 MB |
| **one mapping** | **3** | 0.69, 1.38, 2.75 MiB | **13.7 MB** |
| Mobile, 300 boxes: as before | 17 | 0.88 MiB | 18.2 MB |
| **one mapping** | **1** | 0.88 MiB | **4.2 MB** |
| Mobile, 3,000 boxes: as before | 34 | 0.88, 1.75 MiB | 35.0 MB |
| **one mapping** | **3** | 0.88, 1.75, 3.5 MiB | **8.7 MB** |

* 72 of the 78 shadow cycles in Forward+ (68 in Mobile) went on in the frame's mapping; with the buffer growing, two of
  them took Godot's path of writing every element from 0 into the larger buffer.
* The first and the fifth frames in all eight runs: identical, pixel for pixel, with and without (the omni lights'
  shadows dominant: the sun at 0.15).

## On the RTX (milestone 354)

The RTX 5070 Ti laptop, release template (jobs m354b, m354d):

* The rooftops' demo with the showcase's reserve (512 MiB), off, on, on, off: GPU median 8.86, 9.42, 9.51, 9.73 ms and
  the render thread's 3.29, 3.48, 3.53, 3.69 ms — a drift run after run (the laptop heating), the ABBA means 9.30 against
  9.47 ms and 3.49 against 3.51 ms: no difference.
* Without the reserve: the reference switch 128.4 and 170.8 ms off, 121.3 and 175.7 ms on, sixteen new buffers of the
  ring in its frame either way. A diagnostic build (job m354d) found them made by the particle colliders' heightfields,
  not the shadow cycles (milestone 335's guess): decision 0511.
* Lights Lab at 1080p, three runs each interleaved: the frame 2.677 ± 0.063 against 2.655 ± 0.035 ms, the GPU 2.605
  against 2.583 ms, the render thread 0.264 against 0.270 ms.

## Checks

* The image regression suite with the editor build and the release template (the setting on): 71 of 71 as their
  goldens (`gi_cover` within its known one level), the template's pictures as the editor's.
* `git clang-format`: nothing to change; the class reference (`xmllint`, `make_rst.py --dry-run`) without warnings.

## Decision

KEEP, on: the same pictures; one buffer of the ring where a frame drew a cube shadow per buffer, and memory that is not
kept for the rest of the run. Decision 0490's reserve stays an option (other buffers grow too); the showcase's switch
should need less of it — to measure on the RTX.

## Not done

* (Considered) The shadow passes' instance data at a base offset per cycle, the elements' indices unchanged: every consumer of an
  element's index (the multimesh culling's slots, the occlusion's draws, the cluster levels of detail, the virtual
  maps) would have had to add it; going on with the list's own indices needs none of them changed.

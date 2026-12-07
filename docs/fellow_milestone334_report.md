# FellowEngine — milestone 334 report (the first frame, and what a burst of pipelines starves)

Status: **FINAL** (2026-12-07). Branch `fellow/geometry`. Decisions 0488 and 0489. On the RTX through the night, the
checks on lavapipe.

Milestone 333's hitch sampler left two engine-wide findings; this milestone fixed both:

* **Decision 0488** (on, exact): `frame/lazy_shader_variants_masks`. The rooftops' demo's first frame (warm caches)
  took 1.2-1.8 s, 61-68 % of it the render thread creating shader variants one by one — the first frame's surfaces
  asked for their pipelines' vertex input masks, and each mask came from a created variant (decision 0061 had left them
  uncreated until first asked for; most of the creation is the SPIR-V re-specializer's parsing). The mask now comes
  from the variant's bytecode, and the variant is created by the first pipeline compilation that needs it, on a worker
  thread, in parallel with the others. The first frame 1.2-1.7 s → 0.4-0.5 s, the first 20 frames 2.5-3.1 → 1.7-2.0 s,
  the rest of the demo unchanged.
* **Decision 0489** (on): `autotune/prepare_low_priority`. Autotune's pipelines prepared before an evaluation (decision
  0068) were compiled at high priority: a burst of 33-67 took every worker thread, and the physics step waited for one
  (134-150 ms in a player's first run). At low priority, as Godot compiles the specialized pipelines draws ask for, they
  use a share of the workers. Job m334b, a player's first run with autotune on: the frames at its bursts 66-222 ms →
  12-15 ms; warm runs the same.

## Against milestone 333 (jobs m334c and m333p)

The RTX, the rooftops' demo at 1080p, milestone 334's template (decisions 0488, 0489) with milestone 333's showcase,
three runs and a player's first: the first frame 408-430 ms (milestone 333: 1.6 s), the first 20 frames 1.6-1.7 s
(3.0 s); the rest as milestone 333 left it (p99.9 23.5-25.6 ms, frames over 33.3 ms 2-3 a run; the laptop warmer in
the first two runs, its GPU frames 0.5-0.9 ms longer in every shot). A player's first run: its first frame still 17 s
(Godot's shaders compiled from source: an export with the shader baker skips it), then as the warm runs (p99.9 22.5 ms).

## Checks

* RTX (an RTX 5070 Ti Laptop GPU), jobs m334a and m334b: the tables in the decisions.
* Lavapipe: GI Lab's start to its first frame with 0488 on and off (warm cache).
* The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one
  level), the release template as the editor build.
* `FELLOW_LOG_ALLOCATIONS=1` (environment): each device memory allocation, each buffer and texture of 4 MiB or more and
  each buffer added to one of Godot's rings of mapped buffers, printed as it is made, with the frame (milestone 117's
  counters said how much, not what).

## Next

1. The reference camera's switch in the rooftops' demo (85-130 ms). `FELLOW_LOG_ALLOCATIONS` (new, diagnostics: each
   device memory allocation and each buffer or texture of 4 MiB or more, with its frame; job m335a) names it: in that
   frame 16 new buffers of 11 MiB for the shadow passes' instance data (Godot's ring of mapped instance buffers gets a
   buffer for each time a list is mapped anew in a frame; the shadow caches rebuilt for the new view — four sun
   cascades, six omni faces — and the virtual maps' 44 passes map it many times), and with them a new 256 MiB block of
   host-visible device memory, which holds up the next present on Windows. The ring is kept, so it happens once, at
   the frame with the most maps. Fix: fewer maps (the rebuilt caches appended to the batch's mapping), or the ring
   grown ahead of the peak.
2. The first frame's remaining 0.5 s: the virtual shadow maps' shader group enabled while the workers create variants.
3. Autotune in the showcase again, once its evaluations after a cut no longer draw with the ubershader.

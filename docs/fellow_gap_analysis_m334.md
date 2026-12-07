# FellowEngine — where it stands after milestone 334

Status: assessment, 2026-12-07 (a follow-up to `fellow_gap_analysis_m327.md`). Milestones 328-334: the first half in
the cloud and on the RTX by turns, 333-334 on the RTX through the night (the owner: "use the GPU all night, until at
least 8").

## 1. The milestones

| milestone | decision | what changed | checked |
|---|---|---|---|
| 328 | 0480 KEEP (option) | SDFGI's bounce light only from the probes a cell's face sees (small rooms behind thin walls) | lavapipe, GI Rooms against the path tracer: 1.48 → 0.87 stops off a pixel |
| 328-329 | 0481 MEASURED | where the local virtual maps' soft path spends the osteria's opaque pass: the lookup's work, not its code | RTX: experiments 23-28, each ≤ 0.2 ms of 1.0-1.4 |
| 330 | 0482 KEEP | `FellowHair3D.clump`, `frizz`: locks and stray strands | lavapipe and RTX: under 0.1 ms for four heads |
| 331 | 0483 KEEP (option) | which face of a hit cell lights an SDFGI ray (walls thinner than a cell); with 0480 and the physical bounce feedback | GI Rooms 1.48 → 0.80, GI Arcade 0.38 → 0.27, GI Lab 0.15 → 0.15 stops |
| 332 | — | the showcase with the three (the owner's yes) | RTX: a little nearer the path tracer, +0.06 ms |
| 333 | 0484 REJECTED | SDFGI's probes four cells apart | 0.80 → 0.77 stops; the frame 9.5 → 28 ms |
| 333 | 0485 KEEP (option, the showcase) | a camera cut's SDFGI voxelization spread over frames | RTX, the demo: the cuts' worst frame 28 → 16 ms |
| 333 | 0486 KEEP | the pipeline warm-up's view large enough for the virtual shadow maps | the reference shot's first frames' GPU 61-78 → 17-19 ms |
| 333 | 0487 KEEP (the showcase) | the showcase without autotune | frames over 33 ms 7-10 → 4-5 a run |
| 334 | 0488 KEEP (on) | lazy shader variants' vertex input masks from their bytecode | the demo's first frame 1.2-1.7 → 0.4-0.5 s |
| 334 | 0489 KEEP (on) | autotune's prepared pipelines at low priority | a first run with autotune on: the frames at its bursts 66-222 → 12-15 ms |

## 2. The scores again (judgment, as in m307, m314, m320 and m327)

| area | m327 | now | why |
|---|---|---|---|
| GI | medium | **small-medium** | SDFGI's leaks through thin walls and small rooms closed with three options together (0480, 0483, the physical feedback), the showcase uses them; what is left is the cells' own bounce in a room lit through a doorway (+1.5 stops in GI Rooms) — not the probes' spacing (0484). Lumen's surface cache and its screen probes' detail remain ahead |
| frame pacing | (not scored) | **small** | measured frame by frame for the first time (`demo_perf.gd`): the demo's p99.9 29-31 → 22-23 ms with the median unchanged; the cuts' SDFGI spike spread, the warm-up compiling the game's pipelines, the first frame a second shorter. Left: the reference camera's switch (85-130 ms, 270 MB allocated), the first frame's 0.5 s and the warm-up's next frames, a player's first run's 17 s of shader compilation (an export with the shader baker avoids most of it) |
| characters | medium | medium | the hair's locks and frizz (0482) show only with a real groom; the showcase's people's hair is traced from their cards |
| local lights' look, many shadowed lights | small; small-medium | as in m327 | not worked on (0481 measured the local maps' lookup) |
| vegetation, geometric detail, tools and content | as in m307 | as in m307 | not worked on |

## 3. Learned on the way

* **The worst frames have causes the mean never shows**: the demo's median frame was the same before and after
  milestone 333; its worst frames were five separate causes (SDFGI at a cut, the warm-up's pipelines, autotune's
  bursts, the reference camera's switch, the first frame's shader creation), each found by recording every frame
  with what happened in it — pipelines compiled, ubershader draws, cuts, passes — and then the hitch sampler.
* **One shared pool, one bad tenant**: a burst of high-priority pipeline compilations takes every worker thread, and
  the physics step waits behind it. Speculative work belongs at low priority.
* **A warm-up must look like the game**: a view smaller than the virtual shadow maps' minimum compiled pipelines the
  game never asks for — a perfectly working warm-up, of the wrong thing.
* **Leaks hide deficits** (milestones 328-331): closing SDFGI's leaks darkened rooms whose light had come through
  them; the deficit was the bounce feedback, which the leaks had made look right at half its physical value.

## 4. Next

1. The reference camera's switch (85-130 ms): 16 new 11 MiB buffers of shadow instance data in one frame (each shadow
   cache rebuilt for the new view maps the list anew, and Godot's ring adds a buffer each time), a new 256 MiB block of
   host-visible device memory holding up the present (`FELLOW_LOG_ALLOCATIONS`). Fewer maps, or the ring grown ahead.
2. The first frame's remaining 0.5 s (the virtual shadow maps' shader group enabled while the workers create variants)
   and the warm-up's next frames.
3. Autotune's evaluations after a cut (what a cut brings into view during one), before it is on again in the showcase.
4. The areas not worked on since m293: vegetation near the camera, the people's hair groomed as strands.

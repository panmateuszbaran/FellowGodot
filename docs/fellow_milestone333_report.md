# FellowEngine — milestone 333 report (the demo's frame pacing)

Status: **FINAL** (2026-12-07). Branch `fellow/geometry`. Decisions 0484-0487. On the RTX through the night (the owner:
"use the GPU all night, until at least 8"), the checks on lavapipe in the cloud.

A game is judged by its worst frames as much as by its mean. This milestone measured the rooftops' demo frame by frame
for the first time and removed what made its worst frames:

* **`showcase/tools/demo_perf.gd`**: the demo played through at the real frame rate (1080p, vsync off) and every frame
  recorded — the GPU's, the render thread's and the wall clock's time, its shot, the pipelines compiled, the camera's
  cuts, the draws with the ubershader, the main thread's process and physics times, video memory — with, per shot, the
  median, p95, p99, the worst and the hitches; `--passes=1` adds each pass's time, `--cut_images` saves the frames after
  each cut, `--stats_dump` FellowEngine's statistics around a shot's start, `--warmer_view` the warm-up's view. The
  showcase's `--demo_ref_skip` leaves parts of the reference shot's setup out (diagnostics). Before the milestone, on
  the RTX: a median frame of 9.6-10.2 ms, but a frame of 25-35 ms two frames after each of the demo's 17 camera cuts
  and 144-167 ms at the reference shot's start.
* **Decision 0485** (an option; the showcase uses it): `sdfgi/voxelized_cascades_per_frame` — a cut moves SDFGI's four
  cascades at once and stock voxelizes them all in one frame (`Render SDFGI` 6-12 ms, `SDFGI Occlusion` 2.6-5.5); with 1
  they move one a frame, the waiting ones first, then the finest. The cuts' worst GPU frame 28-29 → 16-17 ms, frames
  over 25 ms 16-27 → 5-7 a run, the p99.9 31-43 → 22-23 ms; the median unchanged. Counting only the cascades voxelized
  whole (the first version) did nothing: the coarser cascades' slabs cost as much as a whole cascade.
* **Decision 0486** (a fix): `FellowPipelineWarmer3D` drew into a 128-pixel view, where the virtual shadow maps are not
  used (under 320 × 240): every pipeline it compiled was one the game's view never asks for. Its view is now large
  enough for them. The reference shot's first frames' GPU 61-78 → 17-19 ms, the establishing shot's draws with the
  ubershader a quarter fewer; the demo's median frame unchanged.
* **Decision 0487**: the showcase without autotune — its evaluations compiled bursts of 33-67 pipelines at the same
  frames of every run, and the materials a cut brought into view during one were drawn with the ubershader (two frames
  of 44-51 ms when the wide climb's cut fell on one); off, frames over 33 ms 7-10 → 4-5 a run, p99.9 33-36 → 23-25 ms,
  no measurable loss.
* **Decision 0484** (rejected, reverted): SDFGI's probes four cells apart instead of eight. GI Rooms against the path
  tracer 0.80 → 0.77 stops off a pixel, nothing in the room the change was for; the osteria's frame 9.5 → 28 ms.

## Before and after (job m333p)

The RTX, the rooftops' demo at 1080p, about 7900 frames a run: before — milestone 331's template, the showcase as
milestone 332 left it (autotune on) — and after — milestone 333's template and project (decisions 0485-0487) —
alternating, three runs each; then one run each as a player's first (APPDATA pointed at an empty folder: Godot's
pipeline, shader and kernel caches empty, the driver's warm). The wall clock between frames from the 61st:

| | before | after | first run, before | first run, after |
|---|---|---|---|---|
| median frame | 9.63-9.75 ms | 9.64-9.71 | 9.65 | 9.63 |
| p99 | 15.51-15.91 | 15.70-15.78 | 15.86 | 15.51 |
| p99.9 | 29.0-31.2 | 22.3-22.9 | 40.3 | 21.4 |
| frames over 25 ms | 14-16 | 3-4 | 20 | 4 |
| frames over 33.3 ms | 2-5 | 2-3 | 9 | 2 |
| the cuts' worst GPU frame (median over the cuts) | 26.3-27.2 ms | 15.1-16.6 | 25.2 | 15.6 |
| the reference shot's worst frame: wall, GPU | 155-166, 75-78 ms | 102-122, 20 | 171, 81 | 108, 20 |
| draws with the ubershader after frame 100 | 38-125 | 18-23 | 177 | 38 |
| frames over 100 ms after the first 20 | 1 | 1 | 3 (autotune's two bursts, 134 and 150 ms; the reference shot) | 1 |
| the median GPU frame | 7.97-8.16 ms | 7.94-8.04 | 7.96 | 8.00 |
| the first 20 frames | 2.9-3.1 s | 3.0 s | 19.0 s | 18.6 s |

The median and the GPU's work are unchanged; the long frames are a quarter as many and the 99.9th percentile a
quarter shorter. What is left above 33 ms: the reference shot's first frame (below) and one or two frames a run at
its start and a cut.

## Found, not fixed

* **The reference shot's first frame** still takes 85-130 ms of wall clock: its camera's switch (not its depth of field,
  sky, sun or the people hidden — job m333l) allocates about 270 MB of device memory (FellowEngine's
  `memory_allocation_bytes`), the present blocks 48 ms and the GPU works about 70 ms outside the frame's passes (the
  hitch sampler, decision 0231). Not yet attributed.
* **A player's first run** (APPDATA pointed at an empty folder: no pipeline, shader or kernel cache of Godot's; the
  driver's own cache warm): the first frame 17 s (the shaders compiled; an export with the shader baker skips most of
  it). With autotune on, its bursts of pipelines took every worker thread and the physics step waited for one 133-175 ms
  (the hitch sampler: `GodotStep3D::step` in `wait_for_group_task_completion`; in one run a physics step of 723 ms, not
  sampled). The showcase no longer has the bursts; the pipeline compilations should still not be able to take every
  worker.
* **The warm start's first frame** (1.7 s) is mostly the SPIR-V re-specializer's work on the shaders created on first
  use (`respv::Shader`, 56-68 % of the samples).
* Two runs out of three of milestone 333's first job (m333b) had a stall of 2-5 s with the GPU idle; none in the 40-odd
  runs since. The laptop's, as far as could be seen.

## Checks

* RTX (an RTX 5070 Ti Laptop GPU), jobs m333a-m333p: the tables in the decisions.
* Lavapipe: GI Rooms against the path tracer (0484); GI Lab's cameras one after another with 0485's setting 0 and 1,
  3 and 12 frames after each cut: the same light within 0.001 stops.
* The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one
  level).

## Next

1. The reference camera's switch (the 270 MB and the GPU's 70 ms outside the passes).
2. Pipeline compilations that cannot starve the physics step (a share of the workers, or threads of their own).
3. Autotune's evaluations: the other variant prepared for what a cut may bring into view, or no evaluation after a cut.

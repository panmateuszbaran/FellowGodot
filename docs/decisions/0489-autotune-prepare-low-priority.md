# 0489 — Autotune's prepared pipelines compiled at low priority: no burst takes every worker thread

Status: **KEEP (on)** (`rendering/fellow/autotune/prepare_low_priority`; the same frames) · Branch `fellow/geometry` · Code:
`forward_clustered/render_forward_clustered.cpp` (`_fellow_prepare_request()`), `servers/rendering/fellow_settings.cpp` ·
Check: the rooftops' demo on the RTX with autotune on, as a player's first run and warm (job m334b); the regression
suite

## Problem

Milestone 333 (decision 0487, jobs m333j and m333p): in a player's first run of the rooftops' demo with autotune on
(the engine's default) two frames of 113-222 ms at the same moments of every run, frames 241 and about 2265, where
autotune prepares an evaluation: decision 0068 compiles, before an evaluation switches a pipeline bit, the other
variant of the pipelines of the materials in view — 33 and 66 of them — and compiled them at high priority. Godot's
worker pool runs high-priority tasks in order on every thread; the physics step's group tasks, queued behind them,
waited (the hitch sampler: `GodotStep3D::step` in `wait_for_group_task_completion`). With warm caches each compilation
is short and the wait is not seen.

Godot compiles the specialized pipelines its draws ask for at low priority (a draw uses the ubershader meanwhile);
low-priority tasks run on at most a share of the threads (`threading/worker_pool/low_priority_thread_ratio`, 0.3).

## Change

`autotune/prepare_low_priority` (on): the prepared pipelines are compiled at low priority. An evaluation still waits
until they are ready (at most 240 frames, as before), now on fewer threads.

## Measurements

RTX, the rooftops' demo at 1080p with autotune on (`--set`), job m334b (milestone 334's template with decision 0488), the
setting on and off alternating, twice each as a player's first run (APPDATA pointed at a new, empty folder each run)
and twice warm:

| | off (high priority) | on (low) |
|---|---|---|
| first run: the longest of the four frames from each of autotune's two bursts (33 and 66 pipelines) | 113, 131 ms; 66, 222 ms | 14, 12 ms; 15, 12 ms |
| first run: frames over 33.3 ms after the first 60 | 6, 4 | 9 (five of 42-45 ms with no pipeline compiled, CPU-side), 3 |
| first run: the reference shot's worst frame (its camera's switch, milestone 333) | 153, 364 ms | 119, 191 |
| warm: median frame, p99.9 | 9.70, 9.64; 22.7, 23.1 ms | 9.63, 9.73; 23.6, 22.8 |
| warm: frames over 33.3 ms | 5, 5 | 5, 4 |

The bursts no longer make long frames; warm runs are the same.

The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one
level), the release template as the editor build.

## Decision

KEEP, on. The showcase keeps autotune off (decision 0487): its evaluations still compile bursts, and what a cut brings
into view during one is drawn with the ubershader.

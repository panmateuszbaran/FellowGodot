# 0487 — The showcase without autotune: its evaluations' pipelines were the demo's mid-game hitches

Status: **KEEP** (the showcase's project: `rendering/fellow/autotune/enabled` false; the engine's default unchanged) ·
Branch `fellow/geometry` · Code: `showcase/project.godot` · Check: the rooftops' demo on the RTX with
`showcase/tools/demo_perf.gd` (job m333o; before and after, job m333p)

## Problem

With decisions 0485 and 0486 the rooftops' demo's remaining hitches past its start came with bursts of pipelines
compiled at the same frames of every run — 33 at frame 241, 67 at frame 2255, 15-52 at others (`demo_perf.gd` counts
`RENDERING_INFO_PIPELINE_COMPILATIONS_*` each frame) — and draws with the ubershader after them; when the wide
climb's cut fell on frame 2255, two frames of 44-51 ms (its opaque pass 35-37 ms). FellowEngine's statistics at frame
241: `autotune_prepare_requests` 33. Autotune (decisions 0020, 0064, 0068: on by default) times the exact options that
depend on the scene — the shadow pyramids' early-outs, light tile culling, persistent instances — by turning them on
and off in blocks of frames, and before an evaluation compiles the other variant of the pipelines in view; a material
that comes into view during the evaluation (a cut) is drawn with the ubershader until its variant compiles.

## Change

The showcase's project turns autotune off. The engine's default stays on: one scene's measurement.

## Measurements

RTX, the rooftops' demo at 1080p, job m333o: the template of job m333h (decisions 0485 and 0486; 0485's setting 1),
autotune on and off alternating, twice each:

| | on | off |
|---|---|---|
| bursts of 10 pipelines or more after frame 100 | 9, 9 | 1, 1 (the reference shot's) |
| draws with the ubershader after frame 100 | 1054, 236 | 906 (the first run), 23 |
| frames over 33.3 ms | 10, 7 | 5, 4 |
| p99.9 | 35.6, 32.8 ms | 25.2, 23.4 |
| median GPU frame | 8.83, 8.26 ms | 9.00, 8.00 |

Autotune's evaluations in this scene saved nothing measurable (the median GPU frame within the runs' spread, the
later pair 0.26 ms faster without it).

Job m333p, a player's first run (Godot's caches empty) before milestone 333 (autotune on) and after: autotune's two
bursts (frames 241 and 2265) made two frames of 134 and 150 ms — the worker threads all compiling, the physics step
waiting for one (the hitch sampler, job m333j) — gone after; the first run's p99.9 40.3 → 21.4 ms.

## Decision

KEEP in the showcase. For the engine: autotune's evaluations should prepare the other variant for every material the
scene may show soon, not only those in view, or not evaluate in the frames after a cut — next.

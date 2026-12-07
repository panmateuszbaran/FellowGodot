# 0486 — The pipeline warm-up's view large enough for the virtual shadow maps

Status: **KEEP** (a fix: `FellowPipelineWarmer3D` with `rendering/fellow/shadows/virtual/enabled` on) · Branch
`fellow/geometry` · Code: `modules/fellow_world/fellow_pipeline_warmer_3d.{h,cpp}` (`_view_side()`) · Check: the rooftops'
demo on the RTX with `showcase/tools/demo_perf.gd` (jobs m333e, m333g, m333h, m333k), `FELLOW_SPECIALIZATION_LOG`; the
regression suite

## Problem

Milestone 333's frame-pacing audit (decision 0485): the rooftops' demo's worst frames are the reference shot's first
two — 144-167 ms of wall clock, the GPU's 75-84 ms, its opaque pass 48-53 ms — in every run, warm caches or not. The
counts of FellowEngine's statistics in the same frames: 10-19 draws with the ubershader (a pipeline not compiled yet),
22-24 pipelines compiled. `FELLOW_SPECIALIZATION_LOG` (job m333e) names them: the colour pass's pipelines of the
house's and the street's materials with the sun's virtual shadow map's code (`fellow_vsm_sun`, `fellow_vsm_quad`) and
without the separate specular buffer (no subsurface material in view: the player and the square's people are hidden
in that shot).

The scene's `FellowPipelineWarmer3D` draws the world, while the scene loads, into a view of `view_size` pixels (128)
set up as the game's. The virtual shadow maps are not used in a view under 320 × 240 pixels (the editor's previews):
every pipeline the warmer compiled was one without them — none of the game's. The game's view compiled its own as
it met materials: during the establishing shot those with the separate specular buffer (the player in view), at the
reference shot those without.

## Change

With virtual shadows on (`rendering/fellow/shadows/virtual/enabled`, FellowEngine on), the warmer's view is at least
√(320 × 240) / the game's 3D scale + 8 pixels a side (286 at scale 1), whatever `view_size` says: large enough for the
virtual maps at the game's scale. Without them, `view_size` as before.

The view's virtual map costs its pool while the warm-up runs (the RTX: video memory 135 MB higher during the
establishing shot), freed with the view when it finishes.

## Measurements

RTX, the rooftops' demo at 1080p, job m333g (milestone 331's template; the demo script's `--warmer_view` sets the
warmer's `view_size` before the scene enters the tree), two runs of each alternating:

| | view 128 (as it was) | view 320 |
|---|---|---|
| the reference shot's colour pipelines without the separate specular buffer compiled before it (`FELLOW_SPECIALIZATION_LOG`) | 0 | 31 |
| compiled at its first frame | 22 | 6 |
| its first frames, the GPU's time | 75, 78 ms | 34, 35 |
| the wall clock's worst | 167, 165 ms | 270 (the first run: the view's own pipelines compiled the first time), 114 |
| draws with the ubershader during the establishing shot | 397, 364 | 826 (the first), 288 |
| the establishing shot's median frame | 12.5, 12.3 ms | 19.2 (the first), 12.4 |

With the change in the engine (job m333h, with decision 0485's `voxelized_cascades_per_frame` 1, three runs): the
reference shot's first frames' GPU 17-19 ms in two runs, 63 in the third; their wall clock 84-89 ms, 128.

Job m333k: the same tree, milestone 333's two templates (decision 0485 alone, and 0485 with this change) alternating,
twice each, the GPU's clock logged (2055-2062 MHz through the four runs):

| | without | with |
|---|---|---|
| the reference shot's first frames, the GPU's time | 65, 61 ms | 19, 19 |
| their wall clock's worst | 215, 150 ms | 127, 98 |
| draws with the ubershader in its first frames | 35, 19 | 10, 15 |
| draws with the ubershader during the establishing shot | 412, 390 | 266, 304 |
| the demo's median GPU frame | 8.05, 8.00 ms | 7.96, 8.04 |

(Job m333h's three runs, 0.8-1 ms a frame slower in every shot than the jobs before and after, were the laptop's,
not the change's.)

The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one
level).

What remains at the reference shot is not the pipelines: the hitch sampler (decision 0231) finds the main thread
waiting for the GPU, and the GPU busy about 100 ms outside the frame's passes before the shot's first frame (job
m333i). Job m333l left each part of the shot's setup out in turn: the realtime sky, the turned sun, the people hidden
and the camera's depth of field each change nothing; without the switch to the shot's camera the stall is gone. The
switch allocates about 270 MB of device memory (FellowEngine's `memory_allocation_bytes`; Godot's buffers +88 MB) and
the present blocks 48 ms (job m333n) — not yet attributed.

## Decision

KEEP: the warm-up compiled the wrong pipelines for any game with virtual shadow maps. A game whose views differ in
other ways the warmer cannot see from its camera (a subsurface material in some shots and not in others, another
camera's attributes) still compiles those pipelines when it meets them.

# 0625 — a pipeline waited for is compiled by the thread that waits

Status: **KEEP** (`rendering/fellow/frame/compile_waited_pipelines`, on, with `skip_uncompiled_draws` only; the frames
are the same) · Branch
`fellow/geometry` · Code: `servers/rendering/renderer_rd/pipeline_hash_map_rd.h`,
`servers/rendering/fellow_settings.{h,cpp}` ·
Check: the exported showcase's cold starts on the RTX (jobs m469c, m469d); `quit_check.py`; the regression suite.

## Problem

Some draws must wait for their pipeline: the 2D renderer's, and every 3D draw when `skip_uncompiled_draws` is off.
Godot queues the compilation on its worker thread pool and waits for the task. During a first start every worker is
compiling a material's pipeline, each for up to several seconds, so the task waits for a free worker while the thread
that needs it sleeps. The hitch sampler showed the showcase's first frame waiting 6.7-7.4 s for one pipeline of its 2D
overlay (job m469c, decision 0624 on).

## Change

When the 2D renderer waits for a pipeline no worker has started, the render thread compiles it itself. One that is
queued is taken over: its task then does nothing. One under way is waited for, as before. A 3D draw that waits does
not do this: it needs what the workers are compiling anyway.

## Measurements

Decision 0624's table: the first frame of a cold start at a median of 14.9 s with neither change, 12.1 s with this one,
8.6 s with both.

With the option off (the default) the first frame waits for the materials' pipelines, about 100 s, and the two changes
gained nothing: the median of six starts was 96.3 s without them and 106.7 s with them (job m469g; three of the six
with them took 114-115 s, one of the six without 108.5 s). Job m469f's five pairs had 98.6 and 100.3 s. So both act
only while `skip_uncompiled_draws` is on.

The regression suite with the release template, both changes acting: 339 of 340 scenes identical; `gi_cover` 1 level
off on 0.08 % of its pixels, SDFGI's known variation. (The first half ran before the takeover was limited to the 2D
renderer, all of it before both were tied to the option.) `quit_check.py` passes with it.

**Correction (the same evening, milestone 471).** This record measured the first frame alone. The second frame then took
6.1-7.6 s, against 0.3-1.5 s without the changes: the third frame came at a median of 15.5 s with both and 14.9 s
without (job m469g). The player got a still picture six seconds sooner, not a moving game.
Decision 0628 removed that wait: the second frame comes 0.2-0.35 s after the first (job m471f).

## Decision

Keep. It needs no worker to be free, and compiles nothing that would not be compiled.

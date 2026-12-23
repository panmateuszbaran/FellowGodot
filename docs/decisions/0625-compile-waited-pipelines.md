# 0625 — a pipeline waited for is compiled by the thread that waits

Status: **KEEP** (`rendering/fellow/frame/compile_waited_pipelines`, on; the frames are the same) · Branch
`fellow/geometry` · Code: `servers/rendering/renderer_rd/pipeline_hash_map_rd.h`, `servers/rendering/fellow_settings.{h,cpp}` ·
Check: the exported showcase's cold starts on the RTX (jobs m469c, m469d); `quit_check.py`; the regression suite.

## Problem

Some draws must wait for their pipeline: the 2D renderer's, and every 3D draw when `skip_uncompiled_draws` is off.
Godot queues the compilation on its worker thread pool and waits for the task. During a first start every worker is
compiling a material's pipeline, each for up to several seconds, so the task waits for a free worker while the thread
that needs it sleeps. The hitch sampler showed the showcase's first frame waiting 6.7-7.4 s for one pipeline of its 2D
overlay (job m469c, decision 0624 on).

## Change

A thread that waits for a pipeline no worker has started compiles it itself. One that is queued is taken over: its task
then does nothing. One under way is waited for, as before.

## Measurements

Decision 0624's table: the first frame of a cold start at a median of 14.9 s with neither change, 12.1 s with this one,
8.6 s with both.

@OFF@

@SUITE@

## Decision

Keep. It needs no worker to be free, and compiles nothing that would not be compiled.

# 0624 — the effects' compute pipelines compiled by the worker threads

Status: **KEEP** (`rendering/fellow/frame/deferred_compute_pipelines`, on, with `skip_uncompiled_draws` only; the
frames are the same) · Branch
`fellow/geometry` · Code: `servers/rendering/rendering_device.{h,cpp}`, `servers/rendering/fellow_settings.{h,cpp}` ·
Check: the exported showcase's cold starts on the RTX (jobs m469a-m469d); the regression suite.

## Problem

An effect makes its compute pipelines when a frame first needs it, on the render thread, one after another. On a
player's first start the driver has none of them cached. `FELLOW_PIPELINES_DEBUG` (milestone 468) names them: the
exported showcase compiled up to 135 on the render thread in its first frame, 5.8 s of about 9 s. The SDF gather's nine
variants alone took 1.5 s, the smoke's simulation about 1 s.

## Change

`RenderingDevice::compute_pipeline_create()`, called on the render thread, hands the compilation to a worker thread and
returns the pipeline at once. The first use (`compute_list_bind_compute_pipeline()`) waits for it. If no worker has
started it by then, the render thread compiles it itself, so a full pool cannot hold it up. A pipeline freed before
anyone started it is not compiled. Pipelines made on other threads, and those of local devices, are made as before.

A compute pipeline the driver refuses is now reported when it is first bound, not when it is made.

## Measurements

The exported showcase with its recorded shaders (decision 0623), cold starts on the RTX 5070 Ti Laptop at 1920x1080,
`skip_uncompiled_draws` on, five starts each in alternating order (job m469d), seconds to the first frame:

| | median | all |
|---|---:|---|
| neither | 14.9 | 13.8, 14.9, 15.7, 14.6, 15.4 |
| this alone | 14.6 | 14.2, 14.4, 16.3, 14.6, 17.5 |
| decision 0625 alone | 12.1 | 10.5, 12.1, 13.9, 10.9, 15.6 |
| **both** | **8.6** | 7.5, 8.0, 8.9, 8.6, 9.8 |

Alone it gained nothing. It took the render thread's own compilations from 6.1 to 2.0 s, but the frame then reached its
2D pass sooner and waited there for one pipeline until the workers were free: 55-67 % of the first frame in the hitch
sampler's profiles (job m469c). Decision 0625 removes that wait.

The final build repeated it (job m469g): 14.1 s with neither, 8.6 s with both.

With the option off (the default) the first frame waits for the materials' pipelines, about 100 s, and the two changes
gained nothing: the median of six starts was 96.3 s without them and 106.7 s with them (job m469g; three of the six
with them took 114-115 s, one of the six without 108.5 s). Job m469f's five pairs had 98.6 and 100.3 s. So both act
only while `skip_uncompiled_draws` is on.

About 2.2-3.0 s of compilation stays on the render thread: raster pipelines of the clouds, the sky and the fog, which
this does not cover, and compute pipelines bound right after they are made.

One of 20 exits in job m469d took 73 s after the game's last print; twelve more starts quit in the same way (job
m469f) and the ten of job m469g ended in 5-10 s. Not explained: a compilation under way is waited for (decision 0622),
and the driver's length for one is not known.

The regression suite with the release template, both changes acting: 339 of 340 scenes identical; `gi_cover` 1 level
off on 0.08 % of its pixels, SDFGI's known variation. (The first half ran before the takeover was limited to the 2D
renderer, all of it before both were tied to the option.)

**Correction (the same evening, milestone 471).** This record measured the first frame alone. The second frame then took
6.1-7.6 s, against 0.3-1.5 s without the changes: the third frame came at a median of 15.5 s with both and 14.9 s
without (job m469g). The player got a still picture six seconds sooner, not a moving game.
Decision 0628 removed that wait: the second frame comes 0.2-0.35 s after the first (job m471f).

## Decision

Keep, together with decision 0625.

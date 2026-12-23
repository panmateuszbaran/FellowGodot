# 0628 — the thread that waits for a group of tasks helps with it

Status: **KEEP** · Branch `fellow/geometry` · Code: `core/object/worker_thread_pool.{h,cpp}`; the waits of a frame in
`godot_step_{2d,3d}.cpp`, `renderer_scene_cull.cpp`, `bvh.h`, `raycast_occlusion_cull.cpp`, `nav_map_{2d,3d}.cpp`,
`text_server_{adv,fb}.cpp`, `fellow_parallel.cpp` and FellowEngine's cloth, hair, motion and terrain nodes · Check: the
first four frame times of cold starts on the RTX (jobs m471d, m471f), the hitch sampler (m471c, m471e); the regression
suite.

## Problem

With `skip_uncompiled_draws` a cold start's first frame came early and its second about 5 s later: a still picture.
The hitch sampler (job m471c) found the main thread in `GodotPhysicsServer3D::step()`, waiting 97 % of that frame for a
group of tasks. All 24 workers were compiling pipelines, each of them for seconds, and the group's tasks stood in the
queue behind them. Stock Godot's `wait_for_group_task_completion()` only sleeps, though the work it waits for is
milliseconds long and nobody has begun it. With physics helped, the same wait moved to the cloths (job m471e).

## Change

`WorkerThreadPool::wait_for_group_task_completion(group, bool help = false)`. With `help`, a thread that is not one of
the pool's runs the elements no worker has started, then waits for those that are running. Workers that come to the
group later find nothing left. A group made from a `Callable` is left to the workers, as before.

The waits a running game's frame makes pass `true`: physics, culling, occlusion, navigation, text shaping, and
FellowEngine's cloth, hair, motion matching, neural motion, terrain and parallel loops. Imports and tools do not.

The callback must not depend on the thread it runs on; none of these does.

## Measurements

The exported showcase's rooftops, cold starts, seconds, medians (job m471d: eight, m471f: ten; the laptop's
state varies between jobs, so the wait between frames is what compares):

| | first frame | second after first | third |
|---|---:|---:|---:|
| physics and culling help (m471d) | 11.7 | 5.3 | 17.0 |
| **every wait of the frame** (m471f) | 11.5 | 0.20 | 11.9 |

The hitch sampler's second start (threshold 0.5 s) reports no frame but the first.

The regression suite with the release template, on a build with decisions 0626 to 0628: 339 of 340 scenes identical;
`gi_cover` 1 level off on 0.08 % of its pixels in one of its two builds, SDFGI's known variation.

## Rejected

* Keeping a few workers free of compiling: a frame then has a few workers, and compiling takes longer for everyone.

## Decision

Keep, always on: the results are the same, only the thread that computes them differs, and a wait can only end sooner.

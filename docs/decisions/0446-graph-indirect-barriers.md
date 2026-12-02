# 0446 — Any read in the barrier before every group with an indirect command (decision 0436's lost GPU)

Status: **KEEP** (`rendering/fellow/frame/graph_indirect_barriers`, Any Read by default; Indirect Read and Off for
comparison; off with FellowEngine disabled: stock's) — a workaround for NVIDIA's Windows driver, not a Vulkan rule ·
Branch `fellow/geometry` · Code: `servers/rendering/rendering_device_graph.cpp`
(`_group_barriers_for_render_commands()`), `servers/rendering/fellow_settings.*` (stat `rd_graph_indirect_barriers`) ·
Check: decision 0436's view (the brazier in the storm, the osteria's chandelier sized: `climb_look.gd
--chandelier_size=0.84`) on the RTX 5070 Ti laptop at 1080p, jobs m299h-n; the frame's time with `climb_look --perf=1`
(job m299m); the regression suite on lavapipe

## Problem

Decision 0436: with the chandelier sized and the brazier's smoke simulated in the storm, NVIDIA's GPU was lost (Xid 13,
`SKEDCHECK36_DEPENDENCE_COUNTER_UNDERFLOW`, in the compute work distributor) or hung in about a third of the runs.
Decision 0444's probe found what keeps it away: the destination access of the barriers the render graph emits widened
to any read — not more waiting, not barriers where the graph emits none, not the source access; and only in the frames
not drawn (the probe in those 0 of 16 runs, in the frames drawn 7 of 16), whose groups are the gas's simulation steps:
about 55 levels in a row, nearly every one an indirect dispatch of `FellowGasVolume3D`'s sparse bricks
(`compute_list_dispatch_indirect` on the arguments `SIM_SPARSE_ACTIVATE` and `SIM_SPARSE_LIST1` count), most behind a
barrier of image layouts alone. Only before the groups with an indirect command: 0 of 16 (job m299k).

The graph's barriers are what Vulkan asks for: a dumped graph of those frames, replayed by
`benchmarks/tools/graph_dump_check.py --stages`, has no read that a barrier did not make visible — the arguments are
made visible to the indirect read by the barrier after their last write, the indirect dispatches after it read them
unchanged. The driver evidently wants more before each.

## Change

`rendering/fellow/frame/graph_indirect_barriers` — the barrier before a group of the graph that holds an indirect
dispatch or draw (a command whose stages include the indirect one) takes, in its destination, the indirect stage and:

* **Any Read** (the default): `MEMORY_READ`;
* Indirect Read: only `INDIRECT_COMMAND_READ`;
* Off: stock's barriers.

A group with none gets one (an execution and memory barrier from the stages before it). Counted:
`rd_graph_indirect_barriers`.

## Measurements

The view with the chandelier sized, interleaved, a hung run killed after a minute (lost or hung / runs):

| job | Off | Indirect Read | Any Read |
|---|---:|---:|---:|
| m299l (eight rounds) | 4 / 8 | 1 / 8 | **0 / 8** |
| m299n (twelve rounds, the default against Off) | 4 / 12 | | **0 / 12** |
| together | 8 / 20 | | **0 / 20** |

The frame's time (the brazier's storm view, the chandelier a point as the showcase has it, every frame drawn at 1080p,
780 frames, four runs each interleaved, job m299m): the viewport's GPU time a frame 10.16 ms off, 10.22 Indirect Read,
10.18 Any Read (runs of one arm 9.93-10.27); the wall clock a frame, which also holds the gas's steps (before the
viewport's timestamps), median 11.54, 11.61, 11.63 ms — under 1 %, within the runs' spread.

The sparse bricks are not all of it: with them off (`fluid/gas_sparse` 1, every pass dispatched directly) 1 of 16 runs
was lost (as is 5 of 16, jobs m299i and m299k); the gas's steps unbatched (`fluid/gas_batch_steps` off) 4 of 8.

The regression suite on lavapipe (the editor build and the release template, Any Read by default): 52 of 52 scenes
exact, the template's pictures the editor build's.

## Decision

KEEP, Any Read by default: the lost GPU of decision 0436 gone in the view that made it (none of 20 runs against 8 of
20; at that rate none of 20 is a chance of 1 in 27 000), at no measurable cost. Indirect Read alone is not enough (1 of
8). Why the sized omni light mattered (decision 0436: never lost with it a point) is not known — it changes the frames'
work and timing around the gas's steps, not their barriers. Rejected: full barriers (`debug/graph_full_barriers`, the same effect, every group
of every frame serialized), dispatching the gas's passes directly (more work for the empty bricks, and not all of it).
The showcase keeps its chandelier a point (decision 0432) until the sized light has been run without loss in its other
views.

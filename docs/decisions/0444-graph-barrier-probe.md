# 0444 — A probe and a dump of the render graph's barriers (decision 0436's lost GPU)

Status: **KEEP as diagnostics** (`rendering/fellow/debug/graph_barrier_probe` with `_types`, `_label`, `_levels`;
`debug/graph_dump` with `_after_idle`, `_following`, `_label`; all off: the frame unchanged) · Branch
`fellow/geometry` · Code: `servers/rendering/rendering_device_graph.{h,cpp}` (`_fellow_probe_barrier_group()`,
`_fellow_dump_group()`), `servers/rendering/rendering_device.cpp` (labels recorded for them without the debug utils),
`servers/rendering/fellow_settings.cpp`, `servers/rendering/renderer_rd/effects/fellow_gas.cpp` (the gas's passes
labelled), `showcase/tools/climb_look.gd` (`--setting=` takes text) · Tool: `benchmarks/tools/graph_dump_check.py`
(new) · Check: decision 0436's view (the brazier in the storm, the osteria's chandelier sized: `climb_look.gd
--chandelier_size=0.84`) on the RTX 5070 Ti laptop at 1080p, jobs m299a-k, about 330 runs of 13 s

## Problem

Decision 0436's lost GPU (NVIDIA's Xid 13, `SKEDCHECK36_DEPENDENCE_COUNTER_UNDERFLOW`, or a hang) stays away when the
render graph's commands are serialized (job m298c, interleaved: as is 3 of 6 runs lost or hung; with
`debug/graph_full_barriers` 0 of 6; with `debug/graph_reorder` off 0 of 6; with NVIDIA's checkpoints before every
command, job m298b, 0 of 18). Full barriers change three things at once: every barrier the graph emits waits for all
commands and makes all memory visible, and a full barrier stands between every two groups of commands (the graph's
levels), also where the graph emits none. Which of them does the frame need, and where?

## The probe

`rendering/fellow/debug/graph_barrier_probe` (flags; read every frame) acts where the graph groups a level's barriers
(`_group_barriers_for_render_commands()`):

| bit | what |
|---:|---|
| 1 | the barriers the graph emits wait for all commands and block all commands (stages widened) |
| 2 | their memory barrier covers any write and any read (access widened) |
| 32, 64 | only the source access widened, only the destination access |
| 4, 8 | where the graph emits none: an execution barrier, a full memory barrier |
| 16 | only before each graph's first group |
| 128, 256 | only in the graphs with the scene's opaque pass (frames drawn), only in the others |
| 512 | only before groups with an indirect dispatch or draw |

1, 2 and 8 together are `graph_full_barriers`. `graph_barrier_probe_types` limits it to groups holding a command of
the given types, `_label` to a debug label's text (the labels are then recorded without the debug utils too),
`_levels` to a level or a range of levels.

`debug/graph_dump` prints graphs — each level, its commands (index in recorded order, type, label, stages, access) and
the barrier before it with its image barriers; with `_after_idle` the graphs with the opaque pass after one without
(the first frame drawn after frames not drawn), `_following` the graphs after them, `_label` the graphs not drawn that
hold a label (the gas's steps); with every command's resources (the driver's buffer or texture, a slice's own view, the
usage). `benchmarks/tools/graph_dump_check.py` replays a dumped graph's barriers (`--from` consecutive graphs,
`--stages` with stage masks) and reports reads no barrier made the last write visible to.

## Measurements

Lost or hung / runs, the chandelier sized, the arms interleaved (eight rounds unless said):

| the probe | m299a | m299b | m299h-k |
|---|---:|---:|---:|
| none (as is) | 1 / 8 | 3 / 8 | 5 / 16 (m299i, m299k) |
| stages widened (1) | 4 / 8 | | |
| access widened (2), with the stages (3), the probe's full barriers (11) | **0 / 24** | | |
| a barrier where none: execution (4), full memory (8) | 1 / 8, 5 / 8 | | |
| full, the first group only (27) | 2 / 8 | | |
| source access widened (32) | | 4 / 8 | |
| destination access widened (64) | | **0 / 8** | |
| 2 before groups with a gas pass, a compute list, a draw list, a copy | | **0 / 32** | |
| 64 in frames drawn only (192) | | | 5 / 8 (m299h) |
| 64 in frames not drawn only (320) | | | **0 / 16** (m299h, m299i) |
| 64 before groups with an indirect command (576), in frames not drawn (832) | | | **0 / 16** (m299k) |

By level (jobs m299e, m299g; the probe 64 on all frames): levels 0-7 2 of 8, 8-11 1 of 8, 12-15 0 of 8, 16-23 0 of 8,
24-31 2 of 8, 32-63 3 of 8, 64-127 0 of 8, 128 on 3 of 8 — levels differ from run to run (the first frame drawn had 98
groups in one run, 154 in another) and between frames drawn and not.

**The dumps.** The first frame drawn after four seconds of none (two frames drawn in a row there) re-voxelizes SDFGI's
cascades, renders the positional shadows, and runs everything drawn; the frames not drawn between hold the burning
objects' steps and, every few frames, the gas's: about 55 levels in a row, nearly every one an indirect dispatch of the
sparse bricks, most behind a barrier of image layouts alone. Replayed with `graph_dump_check.py --stages` (the frames
drawn and the two after them, four frames not drawn with the gas's steps): no read that the graph's barriers do not make
visible, but one depth attachment loaded in the next frame — the graph is right by Vulkan's rules. The one resource used
two ways in a list (decision 0445) did not matter.

**So:** a heavier barrier — any read in its destination — before the gas's chains of indirect dispatches keeps NVIDIA's
GPU from losing count, while what Vulkan asks for does not: decision 0446.

## Decision

KEEP the probe and the dump as diagnostics (off: no change; the labels recorded only while they ask). They found
decision 0446's workaround in about 330 runs on the RTX after the validation layer had found nothing.

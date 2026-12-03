# 0448 — A write of an earlier frame made visible to the next frame's use with the same usage

Status: **KEEP** (`rendering/fellow/frame/graph_frame_barriers`, on; off with FellowEngine disabled: stock's) ·
Branch `fellow/geometry` · Code: `servers/rendering/rendering_device_graph.{h,cpp}` (`_add_command_to_graph()`),
`servers/rendering/rendering_device.cpp`, `servers/rendering/fellow_settings.*` (stat `rd_graph_frame_barriers`) ·
Check: decision 0444's dump of the RTX's frames (job m299h) replayed by `benchmarks/tools/graph_dump_check.py --from
--stages`; four consecutive frames of Fire Lab and Slice Lab dumped and replayed on lavapipe, off and on; the
regression suite

## Problem

`graph_dump_check.py` replaying consecutive graphs of the RTX's dump (decision 0444, job m299h: the first frame drawn
after the gas's steps and the four after it) found four reads that no barrier made visible, all across frames:

* the viewport's depth buffer, written by the transparent pass, used as the depth attachment of the next frame's first
  draw list (twice);
* the tonemapper's output, written as a color attachment, written again by the next frame's tonemapper (twice).

Godot's render graph forgets a resource's writers at the start of a graph (`reset_if_outdated()`): a use with the
usage the resource already has gets no barrier of its own — only the stages of the commands that used it in its last
graph join the source stages of its level's barrier (`previous_frame_stages`): an execution dependency, where the level
has a barrier for something else, and no memory dependency. Consecutive frames are command buffers on one queue with
nothing between them: Vulkan does not make the earlier frame's writes available to the next (a write after a write
needs a memory dependency too). Decision 0054 fixed the same between the command buffers of one frame and noted that
stock does it across frames. The validation layer's submit-time checks (on by default with its synchronization
validation) report none of it on lavapipe in Fire Lab and Slice Lab, off or on — they did not report decision 0054's
either.

## Change

`rendering/fellow/frame/graph_frame_barriers` (on, read every frame): a resource last written in an earlier frame
(decision 0054's record of the graph and the stages that last wrote it), used with the same usage, a writing one (a
depth or color attachment, a storage buffer or image: a read-only usage it kept was entered by a transition whose
barrier made the write visible), before the graph writes it, from stages the write was not yet made visible to, gets a
memory barrier: the write's access from the writer's stages to its own access. Then those stages count as seen.
Counted: `rd_graph_frame_barriers`.

## Measurements

Four consecutive frames dumped on lavapipe (`debug/graph_dump` 4, `_after_idle`, `_following` 3) and replayed with
`graph_dump_check.py --from 0 --graph 3 --stages`:

| | off | on |
|---|---|---|
| Fire Lab | the depth pre-pass's depth attachment, written by the transparent pass two frames before; a glow mip (below) | the glow mip (below) |
| Slice Lab | none | none |

Fire Lab about nine uses a frame given the barrier (738 in 82 frames), Slice Lab about twelve (1 228 in 102). The
barriers emitted are as many with it as without (Fire Lab's frames 14 007, Slice Lab's 305): its accesses join barriers
the levels have anyway. The pictures on lavapipe are the same (the regression suite: every scene of the editor build and
the release template as its golden, but those decision 0447 changes). On the RTX (milestone 300, job m300a, 1080p, three
runs each, interleaved): GI Arcade 1.922 ms a frame without it, 1.947 with it (runs 1.904-1.995); GI Lab 1.680 and 1.680
— within the runs' spread.

The glow mip in both: not a gap — the late-fence report (printed from another thread) cut that level's barrier line in
the log, so the checker read the level as having none; the levels before and after it have the image barrier it needs.

## Decision

KEEP, on: the graph now makes a frame's writes visible to the next frame's uses with the same usage, as Vulkan asks,
at no extra barrier. Not decision 0436's cause (decision 0446 fixed that).

# 0445 — A resource used two ways in one list: usages merged, not the second dropped

Status: **KEEP** (`rendering/fellow/frame/graph_merge_usages`, on; off with FellowEngine disabled: stock's) · Branch
`fellow/geometry` · Code: `servers/rendering/rendering_device_graph.{h,cpp}` (`add_compute_list_usage()`,
`add_draw_list_usage()`, `_fellow_usage_conflict()`), `servers/rendering/fellow_settings.*` (stat
`rd_graph_usage_conflicts`) · Check: the regression suite's fire scene on lavapipe, decision 0436's view on the
RTX 5070 Ti laptop (jobs m299c, m299d), the regression suite

## Problem

Godot's render graph records one usage per resource per compute or draw list: `add_compute_list_usage()` keeps the
first usage a resource is given in a list and drops any other (only development builds, `DEV_ENABLED`, report it:
"Tracker can't have more than one type of usage in the same compute list"). The list's barrier is then built from the
first usage alone:

* a buffer written as storage and read as indirect arguments in one list: the indirect read is not in the barrier;
* a storage image bound read-only at one binding and read-write at another: the list counts as a read, so nothing
  after it waits for its write, and the next writer does not wait for it.

Looking for decision 0436's missing access (decision 0444), every conflict was counted and printed. In the showcase on
the RTX (job m299c) the one kind in the frame: **a texture of 29 × 24** (the brazier's sparse bricks' mask, one texel a
brick) **used as a storage image read and then as read-write in one compute list** of the gas steps — the sparse passes
that write the mask (`SIM_SPARSE_ACTIVATE`, `SIM_SPARSE_CLEAR`, `SIM_SPARSE_LIST1`) bind it read-write at binding 2,
and `_dispatch_sim()` adds it read-only at binding 13, the binding every pass reads it at. On lavapipe, the regression
suite's fire scene: the same, 12 × 16.

## Change

`rendering/fellow/frame/graph_merge_usages` (on): a second, different usage of a resource in one list merges with the
first —

* a buffer's into the general usage (any read and write access, a write for the graph's dependencies);
* a texture's, when both usages have one layout (a storage image read and read-write), into the one that writes;
* a texture's in two layouts (sampled and storage) is left as stock leaves it (no layout serves both; none was seen).

Every conflict is counted (`rd_graph_usage_conflicts`), the first sixteen printed with the list's label.

## Measurements

The regression suite's fire scene on lavapipe, 60 frames at 320 × 180: the brick mask's usages merged in every step,
the picture identical to the one without (bit for bit). The regression suite on lavapipe (the editor build and the
release template): 52 of 52 scenes exact, the template's pictures the editor build's.

On the RTX it does **not** stop decision 0436's lost GPU: the buffers' merge alone (job m299c) 2 of 3 hung, the
textures' too (job m299d) 2 of 3 hung against 1 of 2 without; both jobs stopped early.

## Decision

KEEP, on: the graph's barriers and dependencies follow every usage a list declares; the brazier's mask written in a
list now orders the passes after it. No frame changes on lavapipe. Not decision 0436's cause.

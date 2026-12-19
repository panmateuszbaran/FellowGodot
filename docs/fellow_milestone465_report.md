# FellowEngine — milestone 465 report (motion warping's facings, and clips that turn)

Status: **FINAL** (2026-12-18). Branch `fellow/geometry`. Decision 0619. The cloud container; no GPU.

## What

Milestone 457's `FellowMotionWarp3D` bends a clip's root motion so that the body stands on the place the game gives at
the end of a window marked on the clip. It left the way the body faces to the clip. A vault taken at an angle should
land square to the wall, a sit should end facing out of the chair, a strike facing its foe.

**Facings:** `set_target_facing(name, direction)` gives a window the way the body is to face at its end. Through the
window the body is turned about the up axis, beyond the clip's own turn, by the rest of the difference spread over the
rest of the window. On the step that ends the window it faces that way exactly, and the clip goes on as the body now
faces. A facing can be given with or without a place; changed during the window, it is followed.

**Clips that turn:** working out the clip's own turn showed a fault in milestone 457. The node turned each step's way by
the body's facing at the time. A clip's root positions are in its parent's space, which the root's own turn does not
turn, and the body had already turned with the clip: a clip that walks round a corner went round it twice. A test clip
turning 45° right ended 0.59 m to the side of its root's end. The clip's way is now placed in the clip's own frame,
the body's less the clip's turn since the clip began, as Godot's own documentation shows for root motion. A clip
without a root rotation track moves exactly as before.

![From above: the facing lanes, and a turning clip with milestone 457's rule and now](showcase/motion_warp_facings_m465.png)

## Measurements

`benchmarks/project/bench/motion_warp_check.gd`, now 14 lanes (7 new), at 24, 30, 50, 60 and 144 steps a second:
every window's end on its place within 0.001 mm, every facing within 0.0001° (0.0000 in each run). The milestone 457
lanes give the numbers they gave before.

| lane | at the window's end | turn beyond the clip's |
|---|---|---:|
| 1.5 m ledge, to face 90° left | on its place, facing left | 180°/s |
| the clip turning 45° right, to face ahead | on its place, facing ahead | 90°/s (undoing the clip's) |
| a facing alone, turned round | facing back | 360°/s |
| the turning clip, no place or facing | at the end, where the clip's root ends: 1.300 m ahead, 0.000 aside | — |
| the same, `root_motion_local` on | the same | — |
| the turning clip to a 1.5 m ledge, `root_motion_local` on | on its place | — |

The turning clip with no target, measured with the editor build before this change: 1.071 m ahead and 0.592 m to the
right (at 24 and 60 steps a second alike); now 1.300 m ahead and on its line, as the clip.

With a facing and no place, the body's place at the window's end is the clip's way turned step by step with the body,
so it depends on the step rate (the lane turned round ends 0.338 to 0.358 m behind its start from 24 to 144 steps a
second). Where the place matters, give one.

The regression suite with the release template: 338 of 340 scenes identical; the other two are the known variations
(`gi_cover`, 1 level on 0.08 % of its pixels; `sdfgi_gather`, the release template against the editor build on
0.67 %). No scene uses the node.

## Next

* The vault's planted hand on the top, with a window of its own.
* The clean first-start comparison on the RTX (the people's shaders with and without decision 0609's hook), when the
  GPU is free again.

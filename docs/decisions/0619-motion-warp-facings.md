# 0619 — Motion warping's facings, and the clip's own frame for clips that turn

Status: **KEEP** (windows given a facing; clips with a root rotation track; others as before) · Branch
`fellow/geometry` · Code: `modules/fellow_animation/fellow_motion_warp_3d.{h,cpp}` · Check:
`benchmarks/project/bench/motion_warp_check.gd` (seven lanes added).

## Problem

Decision 0615's `FellowMotionWarp3D` puts the body's origin on a target at a window's end, but leaves its facing to the
clip. A vault taken at an angle should end square to the wall, a sit facing out of the chair, a strike facing its foe:
the game knows the way, the clip does not.

Taking clips that turn (a root rotation track) into account showed a fault in 0615 itself. Each step the node mapped the
clip's way by the body's facing at the time. The root's positions are in its parent's space, which the root's own
rotation does not turn, and the body had already turned with the clip: a clip that walks round a corner went round it
twice. A test clip that turns 45° right through its window and moves straight ahead in its parent's space (1.3 m)
ended, with no target at all, 1.071 m ahead and 0.592 m to the right, 0.63 m from the clip's own end (the editor
build of `fellow/geometry` before this change, 24 and 60 steps a second alike).

## Change

* **Facings.** `set_target_facing(name, direction)` (`get_target_facing`, `has_target_facing`, `remove_target_facing`;
  `clear_targets` clears them too): the way the body's -Z is to point at the window's end, flattened and normalized.
  Each step within the window the node works out where the body would face at the window's end with the clip's own
  remaining turn (its rotation track, from this step on) and turns the body about the up axis by the rest of the
  difference, spread over the rest of the window's time; the step that reaches the end has it facing that way exactly.
  The shorter way round; a facing changed during the window is followed. `get_last_turn()` gives the step's turn
  beyond the clip's (with `apply_motion` off, the game applies it after the clip's rotation). A window with a facing
  and no target keeps the clip's way; `window_started` fires for it too.
* **The clip's frame.** The clip's way (the player's root motion, and the clip's own positions in a window) is placed
  in the clip's frame: the body's, less the clip's own turn the body has followed since the clip began (as
  `AnimationMixer.get_root_motion_rotation_accumulator()`'s example). An extra turn from a facing turns the frame with
  it: after the window, the clip's way goes on as the body now faces. With `root_motion_local` on, the player's local
  position is turned back into the root's parent's space first, so both settings give the same path. The clip's last
  step, whose root motion the stock player clears as it stops, now takes its rotation from the clip too, as its
  position (0615). Without a rotation track nothing changes: the frame is the body's.

## Measurements

`motion_warp_check.gd`, 14 lanes at 24, 30, 50, 60 and 144 steps a second: every window's end on its target within
0.001 mm and every facing within 0.0001° (0.0000 in each), no lane moving before its window otherwise than the clip.
The seven lanes from 0615 give the numbers they gave before (the fastest rise of each, the ends, the path before the
window).

| lane | the window's end | the turn beyond the clip's |
|---|---|---:|
| 1.5 m ledge, to face 90° left | on target, facing it | 180°/s |
| the clip turning 45° right in its window, to face ahead | on target, facing ahead | 90°/s (the clip's, undone) |
| a facing alone (no target), turned round | facing it, where the clip's turned way puts it | 360°/s |
| the turning clip, no target | where the clip's root ends (1.300 m ahead, 0.000 aside), turned 45° right | — |
| the same with the player's root motion local | the same | — |
| the turning clip to a 1.5 m ledge, root motion local | on target | — |

With a facing and no target the place is the clip's way turned step by step with the body, so it depends on the step
rate: the body turned round ends 0.338 to 0.358 m behind its start from 24 to 144 steps a second. Give a target where
the place matters.

The regression suite with the release template: 338 of 340 scenes identical, the other two the known variations
(`gi_cover` and `sdfgi_gather`); no scene uses the node.

## Decision

Keep. A window can now set the way the body faces as well as where it stands, and a clip that turns goes where its
root goes.

## Rejected

* **Turning on the window's last step.** Exact, and a visible snap of up to 180°.
* **Scaling the clip's own turn** (as the rise is scaled): the clips that need a facing (climbs, vaults, sits) barely
  turn of their own; spreading the difference over the window's time, the position's own fallback, works for all.
* **Keeping 0615's mapping by the body's facing at the time** for clips that turn: the corner taken twice (0.63 m off
  for a 45° turn); `root_motion_local` alone would not mend it, as the window's parts come from the clip's positions.

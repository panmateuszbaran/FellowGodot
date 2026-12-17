# 0615 — Motion warping: one clip, any ledge

Status: **KEEP** (a new node; nothing changes without it) · Branch `fellow/geometry` · Code:
`modules/fellow_animation/fellow_motion_warp_3d.{h,cpp}` · Check: `benchmarks/project/bench/motion_warp_check.gd`, eight
lanes at 24, 30, 50, 60 and 144 steps a second.

## Problem

A climb, a vault, a jump onto a box is animated for one height and one distance, and a game's ledges are all heights.
Motion warping bends the clip's root motion so that the character reaches the place the game found, at the moment the
clip has it there: two climbing clips (a low one and a high one) then serve every ledge. Games built on Unreal have it
as a plugin with "warp windows" on the clip; Godot has nothing of the kind.

FellowEngine had part of it. `FellowTraversal3D` (decision 0180) plays a mantle's clip with root motion scaled onto the
ledge: its whole rise by one factor, its whole advance by another, from the first frame to the last. The hands meet the
edge only where the clip's own timing happens to put them, and the run-up before the jump is stretched with the rest.
Decision 0180 left "the hands' contact timing from a clip" for later: "matching its contacts needs per-clip markers".
Motion matching's stride warping (decision 0305) bends the legs' stride, not the way the body goes.

## Change

* **`FellowMotionWarp3D`** (module `fellow_animation`), a `Node` beside the character. It follows the clip the
  `AnimationPlayer` at `animation_player_path` plays and moves the body (`body_path`, `..`) by its root motion
  (`AnimationMixer.root_motion_track`), and within windows it bends that motion so that the body's origin is on each
  window's target at the window's end.
* **Windows** are markers on the clip (`Animation.add_marker`): `<name>_start` and `<name>_end`, or
  `<name>_end` alone (from the clip's start). Targets are world positions given by name, `set_target(name, position)`:
  for a climb, where the clip has the body's origin when the hands take the edge, placed on the ledge the game found. A
  window without a target plays as authored; the root motion outside the windows is the clip's.
* **The warp.** Each step within a window, the rest of the clip's way to the window's end (from this step) is mapped
  onto the rest of the way to the target (from where the body is). Up: the clip's rise scaled by the ratio of the two.
  Across: the clip's way turned towards the target and scaled to its distance. Where the clip barely moves along one of
  them (under 5 cm), would be scaled past `max_scale` (4), or would be turned upside down (a target below the clip's
  rise), the difference is spread over the window's time instead. The step that reaches the window's end puts the body
  on the target; worked out again each step, the warp follows a target that moves.
* **When it runs.** On the player's `mixer_applied`, after each step it plays, whatever its process mode; the frame's
  motion is that step's. Two things the stock player does needed care, both left as they are:
  * the player, stopping at a clip's end, clears its root motion before it emits `mixer_applied`: the clip's last step
    was lost (12 mm on the check's clip, a step of its walk onto the top). The node takes that step from the clip.
  * the player's time adds its steps up: 27 steps of 1/30 s come to 0.8999999, not 0.9. A step within 10 µs of a
    window's end ends it; before that, the step after carried the body 30 mm past the target (the next step's motion).
* **Spaces.** The root track's values are in its node's parent's space (a bone's: its skeleton's, times the skeleton's
  `motion_scale`, as the mixer does); the node takes them to the world through that space's basis, scale included (a
  model imported in centimetres under a skeleton at a hundredth moves in metres). The clip's root rotation is applied
  as it is.
* `apply_motion` (on); off, the game moves the body by `get_last_motion()` (a `CharacterBody3D`'s velocity).
  `window_started(name)` and `window_finished(name)` (also when a window is left for another clip);
  `get_last_window_offset()`: how far the clip as authored would have missed the target. A configuration warning
  without a player, without a root motion track or without a body.

## Measurements

The check's clip is a climb made for a 1.9 m ledge 0.75 m ahead: a run-up (0 to 0.4 s), the jump to the hands' contact
(0.4 to 0.9 s, the window `ledge`: the body's origin then 0.4 m under the top and 0.15 m short of the face), the pull-up
onto the top (to 1.5 s) and a step on (to 2 s). At 60 steps a second:

| lane | at the window's end, off the target | at the end, off the top | before the window, off the clip | peak rise |
|---|---:|---:|---:|---:|
| the clip as authored (no target) | — | 0 mm (1.9 m) | — | 3.5 m/s |
| a 0.75 m ledge | 0.000 mm | 0.000 mm | 0.000 mm | 0.82 m/s |
| 1.5 m | 0.000 mm | 0.000 mm | 0.000 mm | 2.57 m/s |
| 2.5 m | 0.000 mm | 0.001 mm | 0.000 mm | 4.9 m/s |
| 1.9 m, 1.2 m ahead | 0.000 mm | 0.000 mm | 0.000 mm | 3.5 m/s |
| 2.2 m, the body turned 90° | 0.000 mm | 0.000 mm | 0.004 mm | 4.2 m/s |
| 1.5 m, the ledge rising 0.3 m at 0.6 s | 0.000 mm | 0.000 mm | 0.000 mm | 2.96 m/s |
| 1.5 m, a bone in centimetres, the skeleton at 0.01 | 0.000 mm | 0.000 mm | 0.000 mm | 2.57 m/s |

The same at 24, 30, 50 and 144 steps a second (at 24 and 50 no step falls on 0.9 s: the place at 0.9 s, from the step
past it less the clip's way after the window, is on the target). Each lane reaches its ledge's top exactly, the pull-up
and the step on as the clip has them. The rising ledge's lane goes up 2.96 m/s at most, against 2.57 m/s for the
ledge that stays: no jump where the target moves. The work is a few samples of one track a step. The regression suite
with the release template: 338 of 340 scenes identical (`gi_cover`: SDFGI's known variation).

## Decision

Keep. A new node: a scene without it is as before. The showcase's climbs and `FellowTraversal3D` do not use it yet.

## Rejected

* **One scale over the whole clip** (`FellowTraversal3D`'s way): the hands reach the edge at the clip's moment only by
  chance, and what comes before the jump is stretched too.
* **Warping inside `AnimationMixer`**: a change to a stock class for every game; a node does nothing unless a scene has
  it.
* **Mending the player's lost last step in the stock player**: it would change the root motion of every game at the
  end of each clip; the node takes that step from the clip.
* **Turning towards the target** (Unreal's orientation warp): the clip's turn is played as it is. A climb faces its
  wall already; next with a clip that needs it.
* **`AnimationTree`**: its blends have no one clip and time to read windows from; the node follows an `AnimationPlayer`.

## Next

`FellowTraversal3D`'s mantles warped by windows: a clip's `hands` window put on the ledge found (its target the edge
less the clip's hands' place at contact), with the hands' IK from the contact on.

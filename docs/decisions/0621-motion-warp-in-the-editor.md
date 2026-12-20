# 0621 — Motion warping from the editor: targets from nodes, a ready setup, nothing moved in the editor

Status: **KEEP** (scenes that use the new properties or the setup; others as before) · Branch `fellow/geometry` ·
Code: `modules/fellow_animation/fellow_motion_warp_3d.{h,cpp}`, `modules/fellow_editor/fellow_editor_plugin.{h,cpp}` ·
Checks: `benchmarks/project/bench/motion_warp_check.gd` (two lanes added), `benchmarks/tools/editor_check/`
(the setup played as a game: `warp_back.gd`).

## Problem

`FellowMotionWarp3D` (decisions 0615, 0619) took its targets only from code: `set_target()` and
`set_target_facing()` each step or before a window. A designer could not place a ledge's contact, a chair's seat or a
foe in the scene and have a clip reach it. The node also had no setup in the 3D toolbar's FellowEngine menu, which
AGENTS.md asks of a new node.

And the node ran in the editor. A clip previewed in the Animation panel (the player plays it there too) moved the
edited body by the clip's root motion and left it there: with the setup below, previewed for 2 s, the body moved
1.98 m. Nothing in the scene had changed, so there was nothing to undo.

## Change

* **`target_nodes` and `facing_nodes`** (a window's name: a `NodePath` to a `Node3D`, from the node). Each step, before
  the windows are worked out, a window named in `target_nodes` takes its node's global position as its target, one in
  `facing_nodes` its node's -Z flattened onto the ground as its facing. They override `set_target()` and
  `set_target_facing()` for those windows. A moving node is followed, as a target set again each step was. A path that
  leads to no `Node3D` gives a configuration warning naming the window.
* **Not in the editor.** The step returns at once while `Engine.is_editor_hint()` is set.
* **The FellowEngine menu's *Add Motion Warping*.** It adds:
  * `Character`, a body: `Model/Root` with a capsule mesh, and `Model/AnimationPlayer`. The player has a clip `climb`,
    made for a 1.9 m ledge: a run-up, the jump to the hands' contact (markers `ledge_start` 0.4 s and `ledge_end`
    0.9 s), the pull-up, a step on. The player autoplays it with `root_motion_track` `Root`, processed in physics.
  * The body's `FellowMotionWarp3D`, whose window `ledge` follows the marker `LedgeContact` (`target_nodes`).
  * `LedgeContact`, 0.4 m under the top of `Wall`, a 1.5 m box, and 0.15 m short of its face.

  Move the wall and the marker and press play: the same clip climbs it.

## Measurements

`motion_warp_check.gd` at 24, 60 and 144 steps a second, 16 lanes. The two new lanes give the numbers of the lanes they
copy:
* the target a node's, moved 0.3 m up in mid-jump, against `set_target()` moved;
* a node's place and facing, 90° left, against `set_target()` with `set_target_facing()`.

Every window ends on its target within 0.001 mm and every facing within 0.0001°.

The editor check (under xvfb, lavapipe):
* *Add Motion Warping* adds its nine nodes, all owned by the scene, with no configuration warning, and undoes.
* Its clip previewed in the editor for 0.25 s leaves the body where it was, 0 m. Built without the guard, the preview
  moved it 1.98 m.
* The setup saved as a scene and played as a game, its wall and marker raised 0.5 m first, has the body on the marker at
  the window's end (0.000 mm) and on the 2 m top at the clip's end (`warp_back.gd`).
* The rest of the check as before: no failure, one error (the audio driver's).

The regression suite with the release template: 339 of 340 scenes identical (`gi_cover`: SDFGI's known variation); no
scene uses the node.

## Decision

Keep. Motion warping can now be set up and tuned in the editor without code. The node no longer edits a scene by
itself.

## Rejected

* **A target node per window as a separate node type** (a `FellowWarpTarget3D` the window finds by name): one more
  class to learn, and the window's name would live on two nodes; a dictionary on the node that warps keeps it in one
  place.
* **The node's facing taken with its place** (one dictionary): a marker placed for its position would have turned the
  body the way the marker happens to point.

# FellowEngine — milestone 467 report (motion warping from the editor)

Status: **FINAL** (2026-12-20). Branch `fellow/geometry`. Decision 0621. The cloud container; no GPU.

## What

Until now `FellowMotionWarp3D` took its targets only from code. Now it can also be set up in the editor:

* **Targets and facings from nodes.** `target_nodes` and `facing_nodes` map a window's name to a node in the scene. Each
  step the window takes the node's place as its target, or its forward direction as the facing. A marker placed in the
  editor works, and so does an enemy or a platform that moves.
* **A ready setup in the FellowEngine menu.** *Add Motion Warping* adds a body with a climbing clip made for a 1.9 m
  ledge, a 1.5 m wall and a marker for the hands' contact. Move the wall and the marker, press play, and the same clip
  climbs it.
* **A bug fixed: the node acted in the editor.** Previewing a clip in the Animation panel moved the edited body by
  the clip's root motion and left it there (1.98 m with this setup). Nothing in the scene changed, so there was
  nothing to undo. The node now does nothing in the editor.

## Measurements

* `motion_warp_check.gd`, 16 lanes (2 new) at 24, 60 and 144 steps a second: every window's end on its target within
  0.001 mm, every facing within 0.0001°. A target taken from a node, moved in mid-jump, gives exactly the numbers of
  the same target set by code.
* The editor check, under xvfb on lavapipe:
  * *Add Motion Warping* adds nine nodes, all saved with the scene, with no configuration warning, and undoes.
  * Its clip previewed in the editor leaves the body still (built without the fix, the preview moved it 1.98 m).
  * Saved as a scene and played as a game, with its wall and marker raised 0.5 m: the body reaches the marker exactly
    (0.000 mm) and ends on the 2 m top.
  * The rest of the check as before: no failure, one error (the audio driver's).
* The regression suite with the release template: 339 of 340 scenes identical; `gi_cover` 1 level off on 0.08 % of
  its pixels, SDFGI's known variation. No scene uses the node.

## Also this session

* The README on GitHub describes motion warping.
* A post on X (@FellowSheepInc) about motion warping, approved by the owner.
* The vault: a clip keyed again by a parameter search met its numbers (the hand on the top, the legs 3 cm over it) but
  looked wrong to the owner, and was dropped (`wip/m467-vault-try`). The player's Mixamo vault, measured with
  `vault_contact_check.gd` on the owner's library: its hand 0.43-0.58 m from its place on the top (0.11-0.19 m under
  it, 0.26-0.38 m short), its legs up to 0.31 m into walls of 1.0-1.3 m. Warped onto its planted hand (0.13-0.33 s),
  the hand stays within 4 mm of its place, but the legs go 0.03-0.25 m into the walls and the hips jerk (up to 520
  m/s²): not kept.

## Next

* The vault from motion capture: the Mixamo clip's own wall measured, its warp tuned so the legs clear higher walls.
* The clean first-start comparison on the RTX, when the GPU may be used again.

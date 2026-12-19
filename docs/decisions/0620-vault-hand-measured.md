# 0620 — The rooftops' vault: its planted hand measured, and why warping cannot place it yet

Status: **MEASURED** (no change to the engine) · Branch `fellow/geometry` · Check:
`showcase/tools/vault_contact_check.gd` (new) · The experiments: branch `wip/m466-vault`.

## Problem

Milestones 458-459 warped the mantles onto their hands' contact with the edge. The vault was left: its clip's root
rises far less than the body must to clear the wall, and the traversal moves the body (its capsule) on its own path.
How far is the vaulting hand from the top, and can the same warping put it there?

## Measurement

`vault_contact_check.gd`: the rooftops' player (its FellowTraversal3D with its settings and clips, its model posed by
its FellowTraversalPose3D) running at 4 m/s at thin walls (0.3 m deep) of 0.5 to 1.3 m, 60 steps a second, the pose
read when the skeleton is updated (as drawn).

| wall | vault from the face | hand from its place, while planted | above it | short of it | legs in the wall |
|---:|---:|---:|---:|---:|---:|
| 0.5 m | (stepped over, no vault) | | | | |
| 0.7 m | 0.83 m | 0.76-1.02 m | 0.66-0.94 m | 0.23-0.48 m | 0 |
| 0.9 m | 0.83 m | 0.70-1.02 m | 0.60-0.94 m | 0.23-0.48 m | 0 |
| 1.0 m | 0.83 m | 0.68-1.02 m | 0.57-0.94 m | 0.23-0.48 m | 7 mm |
| 1.1 m | 0.83 m | 0.65-1.02 m | 0.54-0.94 m | 0.23-0.48 m | 39 mm |
| 1.3 m | 0.77 m | 0.59-1.03 m | 0.47-0.94 m | 0.29-0.48 m | 0 |

The traversal gives the hand a place on the top and a weight (planted from a quarter of the vault to about a half).
Under a clip the pose does not reach for it: the skeleton goes where the capsule goes, and the capsule's feet clear the
top by 4 cm. The hips pass 0.95 m over the wall, the planted hand as high as they are.

The clip itself (mannequin_anims.py's `clip_vault`, keyed for a 1 m wall) never reaches its wall: its left hand is
0.86 m over its root at 0.12 s, where its keys aim it 0.71 m over (0.15 m short), and 0.92 m at 0.27 s, aimed 0.41 m
(0.51 m short). The arm's IK in Blender could not reach so far below the shoulder from an upright body.

## Experiments (not kept)

* **The hand kept on its place by moving the skeleton** (the pose, weighted by the hand's window): the hand within 5 mm
  while planted; the hips thrown at up to 18 m/s and 800 m/s² (6-8 m/s and 120-140 m/s² now) as the gap of up to 1 m
  is taken up and given back.
* **The path warped onto the hand**, as the mantles: the vault started where the clip starts from the hand's place (0.43
  m from the face, the body running on until there), the body's way and rise warped so that at the clip's contact its
  hand is on its place. The hand on its place at the contact (within 6 mm), 0.40 m off by the release (the clip's own
  arm); the hips at most 4.7 m/s. But the body, low and close as the clip has it, took the legs 0.69-1.26 m into the
  wall (the run-up's leading foot into its face, the tucked legs through its top).
* **The same way, the capsule's rise kept and the skeleton let down under it** by the hips' drop the traversal already
  gives the hands-on vault: the hand 0.52 m off, the legs 0.45-0.70 m into the wall.

## Decision

Measured; the engine stays as it is. A clip whose hand does not reach its own wall cannot be warped onto the wall: put
where its hand touches, its legs go through. The vault needs its clip keyed again (the torso over the planted hand, the
arm reaching the top, the legs tucked over it) in mannequin_anims.py, in Blender; with that clip, the warp tried here
(kept on `wip/m466-vault`) and the check can place it.

# FellowEngine — milestone 466 report (the rooftops' vault: its planted hand measured)

Status: **FINAL** (2026-12-19). Branch `fellow/geometry`. Decision 0620 (MEASURED). The cloud container; no GPU.
The engine is unchanged: no regression suite (a new check and documents only).

## What

Milestones 458-459 put the mantling hands on the edge. Does the same work for the vault, where the runner plants one
hand on a low wall and swings over it? A new check, `showcase/tools/vault_contact_check.gd`, runs the rooftops' player
at walls of 0.5 to 1.3 m and reads the pose as it is drawn.

![From the side: the vaulting hand, the hips and the capsule's path over three walls](showcase/vault_hand_m466.png)

## Findings

* **The hand never touches the wall.** While it should be planted it is 0.6 to 1.0 m from its place on the top: 0.5 to
  0.9 m above it and 0.2 to 0.5 m short of it, at every height. The legs clear the wall (at most 4 cm in).
* **Why:** the traversal lifts the body so that its capsule clears the top by 4 cm, and under a clip the pose puts the
  skeleton where the capsule is. The hips pass 0.95 m over the wall.
* **The clip itself does not reach its own 1 m wall.** Its left hand is 0.15 m short of where its keys aim it at the
  contact and 0.51 m short at the release: an upright body cannot reach that far down.

## Tried, not kept

| what | the hand while planted | the body |
|---|---|---|
| today | 0.6-1.0 m off | hips at most 6-8 m/s, legs clear |
| the skeleton moved to keep the hand on its place | within 5 mm | hips thrown at 18 m/s |
| the path warped onto the hand, as the mantles | 6 mm off at the contact, 0.40 m at release | legs 0.7-1.3 m in it |
| that way, with the skeleton let down under the capsule | 0.52 m off | legs 0.45-0.70 m in it |

A clip whose hand does not reach its own wall cannot be warped onto a wall: placed where its hand touches, its legs go
through. The experiments are kept on branch `wip/m466-vault` for a better clip.

## Next

* The vault clip keyed again in mannequin_anims.py (Blender): the torso over the planted hand, the arm reaching the top,
  the legs tucked over it. Then the warp tried here, checked with `vault_contact_check.gd`.
* The clean first-start comparison on the RTX, when the GPU may be used again.

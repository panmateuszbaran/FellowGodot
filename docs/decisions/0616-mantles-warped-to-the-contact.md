# 0616 — Mantles warped to the hands' contact

Status: **KEEP** (a clip's markers turn it on; the rooftops' two mantle clips have them) · Branch `fellow/geometry` ·
Code: `modules/fellow_animation/fellow_traversal_3d.{h,cpp}`, `showcase/tools/build_rooftops.gd`, the rooftops'
`clip_mantle_low.res` and `clip_mantle_high.res` · Check: `showcase/tools/mantle_contact_check.gd` (new), the bench's
`traversal_check.gd` and `climb_check.gd` as before.

## Problem

`FellowTraversal3D` plays a mantle's clip with its root motion scaled onto the ledge (decision 0180): its whole rise by
one factor, its whole way along the ground by another, from the first frame to the last. The rooftops' two clips
(`mannequin_anims.py`) put the hands on the edge at a moment: the low one at 0.14 s of its 0.6 s, onto a 1.0 m ledge;
the high one at 0.24 s of its 1.1 s, onto 1.85 m. With one scale the body is at the clip's place at that moment only on
the clip's own ledge, and the way along the ground scaled from where the mantle starts (0.8 to 0.9 m back from the edge,
running) has gone a tenth of the way to the wall by then. At the clip's contact, where its hands were against the holds
the traversal gives them (`mantle_contact_check.gd`, nine ledges):

| ledge | clip | hands over the holds | short of them | to them |
|---|---|---:|---:|---:|
| 1.10 m | low | −88 mm | 367 mm | 377 mm |
| 1.25 m | low | −229 mm | 367 mm | 432 mm |
| 1.70 m | high | 112 mm | 550 mm | 561 mm |
| 1.85 m | high | −18 mm | 458 mm | 458 mm |
| 2.30 m | high | −406 mm | 504 mm | 647 mm |

The pose node's hand IK, at full weight from a sixth of the high mantle on, reached for holds 0.4 to 0.6 m away: the
arms stretched out towards a wall the body was not at (the rooftops' mannequin, filmed from the side at the contact).
Decision 0180 had left the contact's timing for "per-clip markers"; milestone 457 made the warp for them
(`FellowMotionWarp3D`, decision 0615).

## Change

* **The window.** A `low_clip` or `high_clip` with a marker `hands_end` (and `hands_start` where the window begins,
  else at the clip's start) is warped by that window, as `FellowMotionWarp3D` warps one: the clip's motion up to the
  contact goes onto the way to where the clip has its root when the hands take the edge, measured back from the top
  (the rise and the way along the ground that are left after the contact, taken off the top and the end); after the
  contact the clip's pull-up as it is. Each part's motion scaled by at most 4 (`CONTACT_MAX_SCALE`), the difference
  spread over its time where it would be more, or where the clip barely moves (under 5 cm).
* **A ledge lower than the pull-up** (under 1.59 m for the high clip, 0.94 m for the low): the contact cannot be as far
  under the top as in the clip without the feet starting under the ground. The contact is then where the feet started,
  and the pull-up after it is scaled down onto the ledge. The hands come to the contact higher than the edge.
* **The hold** off the wall's face (decision 0337) works on the warped way as on the scaled one: by the contact the
  body is at the wall, its capsule off the face.
* **The clips.** `build_rooftops.gd` marks the rooftops' two mantle clips where `mannequin_anims.py` keys the hands
  onto the edge (`MANTLE_CONTACTS`: 0.14 s, 0.24 s), and the clips in the repository have the markers (saved
  compressed as the build saves them; their tracks key for key as before). The vault and the climb up from a hang have
  none: the vault's hand is planted on the top, and the hang's hands are on the edge from its start.
* Clips without the marker play as before, to the bit (the bench's `traversal_check.gd`, whose clip lane has none, as
  before).

## Measurements

`showcase/tools/mantle_contact_check.gd`: the rooftops' capsule running at 3 m/s at walls of 0.9 to 2.3 m, the clips'
hands at their contact (the mannequin's skeleton posed by the clip as `FellowTraversalPose3D` poses it, where the body
is) against the holds; with the markers taken off (`--windows=0`) and with them:

| ledge | clip | over the holds, before → after | short of them | to them | peak rise |
|---|---|---:|---:|---:|---:|
| 0.90 m (under the pull-up) | low | 99 → 46 mm | 407 → 123 mm | 419 → 132 mm | 4.7 → 5.0 m/s |
| 1.10 m | low | −88 → −5 mm | 367 → 123 mm | 377 → 123 mm | 5.7 → 5.2 m/s |
| 1.25 m | low | −229 → −2 mm | 367 → 123 mm | 432 → 123 mm | 6.5 → 5.2 m/s |
| 1.50 m (under the pull-up) | high | 285 → 86 mm | 550 → 95 mm | 619 → 128 mm | 3.4 → 3.9 m/s |
| 1.70 m | high | 112 → −14 mm | 550 → 95 mm | 561 → 96 mm | 3.8 → 4.2 m/s |
| 1.85 m | high | −18 → −18 mm | 458 → 94 mm | 458 → 96 mm | 4.2 → 4.2 m/s |
| 2.00 m | high | −147 → −22 mm | 504 → 95 mm | 525 → 97 mm | 4.5 → 4.2 m/s |
| 2.15 m | high | −277 → −26 mm | 504 → 95 mm | 575 → 98 mm | 4.8 → 5.5 m/s |
| 2.30 m | high | −406 → −30 mm | 504 → 95 mm | 647 → 99 mm | 5.2 → 6.9 m/s |

The hands at the edge's height within 30 mm where the ledge is not under the pull-up (from 88 to 406 mm off), and the
body at the wall: what is left, 95 to 123 mm short, is the capsule held off the face (its radius and 3 cm) while the
clip's hands at the contact are 0.30 m ahead of its root; the hand IK closes it. Every lane ends on its top, as before.

The cost: the high clip rises 0.26 m to its contact, and onto 2.3 m the window scales that by 2.7. The body's fastest
rise goes from 5.2 to 6.9 m/s there, for a tenth of a second (before, the whole mantle was scaled, the pull-up with
it). The clip's time is kept; slowing its jump onto a high ledge is next.

The regression suite with the release template: 339 of 340 scenes identical (`traversal` among them; `gi_cover`:
SDFGI's known variation).

## Decision

Keep. The rooftops' mantles put the hands on the edge when the clip grips it, at every height the traversal takes.

## Rejected

* **The hands' place from the clip itself** (the skeleton's forward kinematics at the marker, the root put where the
  hands reach the holds): the traversal has no skeleton; measured back from the top, the clip's own layout gives the
  same within the 30 mm above, without one.
* **The hand IK eased in to the contact** (in place of the high mantle's 0 to 0.16 of its progress): with the hands
  from the clip on the edge at the contact, unchanged; the poses with the warp look right as they are (the side views).
* **Changing the clip's time**: next, measured on its own.

## Next

* The jump onto a high ledge slowed (the window's time stretched where its rise is scaled up, as a jump that goes
  higher takes longer): 6.9 m/s at 2.3 m.
* The vault's planted hand on the top, with a window of its own.

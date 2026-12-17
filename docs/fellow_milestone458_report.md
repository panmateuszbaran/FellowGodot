# FellowEngine — milestone 458 report (mantles warped to the hands' contact)

Status: **FINAL** (2026-12-17). Branch `fellow/geometry`. Decision 0616. The cloud container; no GPU.

## What

Milestone 457 made motion warping: a clip's root motion bent within a window so that the body reaches a target. This
milestone puts it under the rooftops' climbing. `FellowTraversal3D` scaled a mantle clip's whole root motion onto the
ledge, so the hands met the edge at the clip's moment only on the clip's own ledge (1.0 m for the low clip, 1.85 m for
the high one). At that moment the body was also still 0.4 to 0.6 m back from the wall, and the arms reached for an edge
they could not get to.

**The change (decision 0616):**

* A mantle clip with a marker `hands_end` (its hands' contact with the edge) is warped by that window. Up to the
  contact, the body goes to where the clip has it when the hands take the edge, measured back from the top. After it,
  the clip's pull-up plays as it is.
* A ledge lower than the clip's pull-up cannot be reached that way without the feet starting under the ground. There
  the pull-up is scaled down instead, and the hands come to the edge a little high.
* The rooftops' low and high mantle clips are marked where their hands grip (0.14 s and 0.24 s). Clips without the
  marker play exactly as before.

## Measurements

`showcase/tools/mantle_contact_check.gd`: the rooftops' capsule running at walls of 0.9 to 2.3 m. At the clip's
contact, the distance from the clip's hands to the holds:

| ledge | before | after | hands over the holds, after |
|---|---:|---:|---:|
| 1.10 m (low clip) | 377 mm | 123 mm | −5 mm |
| 1.25 m (low) | 432 mm | 123 mm | −2 mm |
| 1.70 m (high clip) | 561 mm | 96 mm | −14 mm |
| 1.85 m (high) | 458 mm | 96 mm | −18 mm |
| 2.00 m (high) | 525 mm | 97 mm | −22 mm |
| 2.30 m (high) | 647 mm | 99 mm | −30 mm |

The hands are at the edge's height within 30 mm. The 0.1 m left is the capsule held off the wall's face; the hand IK
closes it. On ledges under the pull-up (0.9 and 1.5 m), the distance goes from 419 to 132 mm and from 619 to 128 mm,
with the hands 46 and 86 mm over the edge.

The cost: onto a 2.3 m ledge the high clip's jump to the contact is scaled 2.7 times, and the body's fastest rise goes
from 5.2 to 6.9 m/s for a tenth of a second. Slowing that jump is next.

The bench's `traversal_check.gd` and `climb_check.gd` pass as before.

The regression suite with the release template: 339 of 340 scenes identical to their goldens (`traversal` among
them); `gi_cover` 1 level off in 0.08 % of its pixels: SDFGI's known variation.

## Next

* The jump onto a high ledge slowed: the window's time stretched when its rise is scaled up.
* The vault's planted hand, with a window of its own.

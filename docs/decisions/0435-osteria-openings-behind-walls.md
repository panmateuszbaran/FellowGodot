# 0435 — The osteria's thin dark arches: the building's other openings through its walls

Status: **KEEP** (the showcase) · Branch `fellow/geometry` · Showcase: `showcase/scripts/rooftops_osteria.gd`
(`_behind_walls()`, from `_open_front()`) · Check: `climb_look.gd --program=osteria` on the RTX 5070 Ti laptop (1080p:
inside at night and by day, from the door; the square by day), jobs m293c-f; the building's mesh measured in the cloud
editor build

## Problem

Since the osteria was first looked at on the RTX (milestone 290), thin dark arches stood on its walls: one over the
shelves on the left wall, one on the back wall left of the fireplace's hood, a wide one right of it — semicircular tops
on two upright lines, one or two pixels wide at 1080p, by day and at night.

## Diagnosis

Not light. They stayed with the fireplace's light's shadow a cube's instead of a dual paraboloid's, with every omni
light's a cube's, without SDFGI, without the screen gather (job m293c), and with the walls' plaster shader without its
fallen patches (job m293d: a guess at the noise's threshold drawing slivers — reverted).

Their shape gave them away: the building's own ground-floor openings. CasaRosa (`build_rooftops_models.py`, 10 × 9 m)
has arched windows on both side facades and the back and a door at the back, as well as the two shop arches on the
front the osteria opens. Measured in its mesh: their glass stands at x ±4.65 and z −4.15, the back door at z −4.2 — and
the room's walls at x ±4.75 and z −4.25 (`ROOM_X`, `ROOM_BACK`). Each opening's reveal, 0.45 m deep from the rusticated
facade, came 0.1 m through the plaster into the room; its glass and door face the street, culled from inside. What the
room showed of them was the reveals' arched intrados where they cross the wall: thin dark arches.

## Change

`_open_front()` already works on a copy of the building's mesh (the front arches' glass taken out). `_behind_walls()`
moves every vertex of that copy that lies in the room — the ground floor, inside the walls' inner faces, not at the
front — to 2 cm behind the wall nearest it, and rebuilds the surfaces it touched (three: the rusticated stone, the
dark wood, the glass; 10 ms once). From the street the side and back openings' reveals are 0.1 m shallower, their glass
and door where the room's walls are.

## Result

Figure `docs/showcase/osteria_arches_m293.jpg` (inside at night, before and after): the arches are gone from all three
walls, by day as at night. From the door and on the square by day the frames are the same (mean difference 0.5-0.6
levels, the fire and the people moving).

## Decision

KEEP.

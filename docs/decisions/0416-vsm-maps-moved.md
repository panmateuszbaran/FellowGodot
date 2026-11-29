# 0416 — The virtual shadow map's per-frame maps reserved and moved

Status: **KEEP** (no setting: the same result, less work) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_scene_cull.cpp` (`_fellow_vsm_update`: the prediction's maps of decision 0412, the dynamic
casters' boxes of decision 0396) · Check: `climb_look.gd` on the RTX (the map's CPU update), `vsm_look.gd` on
lavapipe, the regression suite

## Problem

Decision 0412's prediction costs the map's CPU update 0.03-0.12 ms a frame. Each frame it builds two hash maps (last
frame's dynamic casters, the casters seen and since when) and copied the second into the map's state; the dynamic
casters' boxes (decision 0396) were copied the same way — some 600 entries inserted twice a frame in the showcase.

## Change

The three maps reserved for last frame's count (no rehashing as they fill) and moved into the state instead of copied.

## Checks

* RTX 5070 Ti Laptop, 1920 × 1080, the showcase, the binary before against this one, two rounds alternating — the map's
  CPU update: the square 593-649 → 544-649 µs, the demo 652-696 → 618-699 µs, the orbit 684-704 → 646-706 µs: 30-50 µs
  less in the first round, the same in the second (the runs' spread is as large).
* lavapipe, `vsm_look.gd` (a view turned back to, soft): the same pixels.
* The regression suite: 48 of 48 exact.

## Decision

KEEP: the same result for less work, though under the runs' spread on the RTX.

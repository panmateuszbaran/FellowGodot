# 0454 — The osteria's chandelier sized by default

Status: **KEEP** (the showcase: `rooftops_osteria.gd`'s `chandelier_size`, 0.42 m; tools: `--chandelier_size=0` a point)
· Branch `fellow/geometry` · Code: `showcase/scripts/rooftops_osteria.gd` · Check: the osteria on the RTX 5070 Ti laptop
at 1080p — inside at the default hour and at night, from the square's door at night, the player walking in at night,
the chandelier a point and sized (job m303a); its cost (milestone 301, jobs m301b and m301h); decision 0436's storm view
with it sized (decision 0446's jobs)

## Problem

Since decision 0432 the chandelier's light has been a point that casts no shadow from the chandelier itself: its rods and
ring had thrown hard wedges up the walls. Its soft shadows (the light given a size: the hams', the hood's, the people's
and the bottles' shadows softened) were left a tool, at 1-2 ms of the frame and with the lost GPU of decision 0436
around them. Decision 0436 is fixed (decision 0446: none of 20 runs of its storm view with the chandelier sized lost,
against 8 of 20 before), and milestone 301 measured the size's cost inside: 0.8-0.9 ms at 1080p (8.77 → 9.58 ms a
frame), 41 runs with it sized and none lost. The owner: 0.85 ms is fine if it looks better.

## Change

`chandelier_size` 0.42 m by default: the ring's radius, the candles' circle. Godot's size is the light's radius — the
disk the soft shadows' blocker search and filter sample (`soft_shadow_size` in light space) and the angular radius of
its highlights (atan(size / distance)) — so decision 0432's 0.84 m, the ring's diameter, made a light twice the ring.

## Measurements

The RTX (job m303a, the chandelier 0.84 m and the highlights as stock had them, before decision 0453): with the size,
the shadows of the people at the counter, the bottles on the shelves, the hams and the benches go soft; the wall
behind the counter loses the bottles' hard silhouettes; the room's light the same. And the bottles became rows of
saturated white bars: stock's highlights of sized lights (decision 0453 makes them the light's reflected disk at its own
brightness). The look with 0.42 m and decision 0453 together was not seen on the RTX (the GPU not in use at the end of
milestone 303; the cloud's lavapipe runs out of memory on the showcase): a job is ready (`m303c`).

## Decision

KEEP: the owner's choice of soft shadows at 0.8-0.9 ms, with the ring's radius as the light's size and decision 0453's
highlights. `--chandelier_size=0` gives the point back.

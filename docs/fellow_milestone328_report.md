# FellowEngine — milestone 328 report (small rooms and thin walls in SDFGI)

Status: **FINAL** (2026-12-06). Branch `fellow/geometry`. Decision 0480; decision 0481's measurements. In the cloud
(lavapipe) and on the RTX (the owner: the GPU again from the 6th).

The gap analysis after milestone 327 named GI's thin geometry and small rooms the largest visible gap not worked on
since milestone 293: SDFGI's probes stand 1.6 m apart, and a room smaller than that, behind walls thinner than a cell,
was lit by the next room, the open air and the probes inside its walls.

* **FellowBench's GI Rooms** (`benchmarks/project/scenes/gi_rooms.gd`): two small rooms behind 10-15 cm walls (one lit
  through a window, one only through a doorway), a sealed closet of 5 cm boards in the sun, a corridor open at one end;
  against sixteen path-traced bounces the screen gather was +2.40 stops in the room lit through the doorway, +1.60 in
  the corridor, and lit the closet.
* **Decision 0480** (an option, off): `sdfgi/bounce_probe_visibility` — each face of SDFGI's cells takes its bounce light
  only from the probes it sees through the distance field (marched from the empty cell in front of the face; a probe
  inside a solid unseen), a face that sees few of its probes that share of their light (`bounce_probe_visibility_share`,
  0.5). Four versions measured on the way: the first hid every probe within 30 degrees of the surface (right in the dark
  room for a wrong reason), the honest march let the lit room's probes in through the doorway at full weight and the
  probes inside the walls in at all.
* **The local maps' lookup** (jobs m328a, m328b on the RTX; decision 0481): its cost in the osteria's opaque pass is its
  work, not its code — compiled but never run, the pass is the atlas's (3.1 ms); looked up, 4.2; no positional shadow
  looked up, 2.7. Experiments 25 and 27 added to split the work (job m328c).

## Checks

* Lavapipe, 320 × 180, against sixteen path-traced bounces (the screen gather): GI Rooms 1.48 → 0.87 stops off a pixel
  (the doorway's room +2.40 → +1.13, the corridor +1.60 → +0.47, the lit room +0.26 → −0.06, the closet's light
  0.043 → 0.016 where the path tracer's is black); GI Lab's open view unchanged, its room −0.10 → −0.29 and its dark
  room −0.05 → −0.18 (the light from outside had hidden the gather's own deficit); its sealed box 0.0069 → 0.0030.
* The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one
  level).

## Next

1. The same visibility in the gather's own reading of the probes (its pixels read the probes round them; decision 0447
   skips only those inside a solid): what is left of the doorway room's +1.1 stops.
2. Job m328c's numbers: the visibility's GPU time in the osteria, experiments 25 and 27 (the lookup's search and filter
   against its texel reads).

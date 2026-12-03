# FellowEngine — milestone 300 report (milestone 299 on the RTX; SDFGI's room error traced to its probes' visibility)

Status: **FINAL** (2026-12-03). Branch `fellow/geometry`. Decision 0449; decisions 0447 and 0448 checked on the RTX. In
the cloud (lavapipe) and, from 00:38 when the owner allowed the GPU, on the RTX 5070 Ti laptop (job m300a, 20 minutes:
two captures of 12-15 s per arm and 24 timed runs at 1080p).

* **Decision 0447 holds on the RTX.** Embedded probes left out of SDFGI's gather: GI Lab's room 0.57 / 0.54 → 0.41 /
  0.41 stops off a pixel at 1280 × 720 against the RTX's own path-traced reference (job m296a), the outdoor views as they
  were (0.02-0.03); GI Arcade 0.46 → 0.39, all four views better. It costs 0.07-0.09 ms of the GI pass at 1080p (GI
  Lab 1.613 → 1.680 ms a frame, GI Arcade 1.827 → 1.947).
* **Decision 0448 costs nothing measurable** (the frame barriers off and on: GI Arcade 1.922 and 1.947 ms, runs
  1.904-1.995; GI Lab 1.680 and 1.680).
* **What is left of SDFGI's error in rooms is visibility** (decision 0449). The floor by GI Lab's window wall gets 10-30
  times the path tracer's first bounce. Two fixes were built and measured on lavapipe, and removed:
  * contact occlusion through the distance field (five cones within a probe spacing) darkens everything near
    anything — the room 0.41 → 0.48 (a quarter of a stop too dark), GI Arcade 0.33 → 0.52;
  * an ambient cube in place of the probes' spherical harmonics (no light from behind a face; the harmonics' ringing
    gives a floor under a probe that sees a sunlit patch 3.7 % of it) changed that floor by under 5 % — GI Lab 0.41 →
    0.39, GI Arcade 0.33 → 0.36. Its first version took the cosines in SDFGI's vertically stretched space (floors 20 %
    too bright, walls 11 % too dark).

  The environment's occlusion (Godot's per-probe flood fill) takes the floor's excess away: GI Lab 0.41 → 0.35 (the
  RTX), its sealed box's leak an eighth; but GI Arcade 0.39 → 0.41 and 0.07-0.10 ms at 1080p — left to the environment.

## Checks

* GI Lab and GI Arcade against the path tracer: lavapipe at 320 × 180 (two and four views), the RTX at 1280 × 720 (five
  and four views; job m300a against job m296a's references).
* The GPU time at 1080p on the RTX: three runs per arm, interleaved, after a heat soak, per pass (`--profile`).
* No code change kept: the source is milestone 299's (the regression suite's 52 scenes as then).

## Next

1. A visibility of FellowEngine's own for SDFGI's probes — the distance field marched from a point towards each of its
   eight probes, or a depth per probe as DDGI keeps — to take the room's excess away without the environment's
   occlusion's loss outdoors.
2. Decision 0447's check cheaper: the probes' insideness written once per probe (a small texture) in place of eight
   reads of the distance field per pixel.
3. The sized chandelier back in the showcase once its other views run without loss (milestone 298's Next 1).

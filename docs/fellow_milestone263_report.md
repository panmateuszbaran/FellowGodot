# FellowEngine — milestone 263 report (the pages no pixel asks for any more)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decisions 0404 (REJECT), 0405.

Decision 0401's open point: with the camera orbiting the hay cart at 90°/s the virtual shadow map cost more than the
cascades alone (the shadow passes 2.56-2.78 against 1.81-1.98 ms).

* **Distant movers' pages made again less often** (decision 0404, rejected, taken out): a dynamic caster farther than
  10-20 m across the light had its pages made again one frame in 2 or 4. A hundred and fifty casters held a frame, no
  frame faster: their pages are few.
* **The drawn pages taken apart** (new statistics, `climb_look.gd` printing their means): nearly every page drawn is
  one made again for the people over it, and the moving views multiply those of the finest levels (2 to 8 mm texels):
  the orbit 314 of its 404 pages a frame, the demo 437 of 499, the still cart 91 of 167. A page stays resident after
  its pixels have gone and was made again every frame a person's box covered it; a pixel only looks up its own level
  and coarser ones.
* **Those pages hold the static casters alone** (decision 0405, `shadows/virtual/unasked_static`, on): the near band's
  rule (decision 0401) for the levels under it. A page no pixel asks for any more is made again from its static layer
  once and no longer for the people over it; asked for again, it is made again with them — a frame or three late, as a
  page not resident always was.
* RTX, two runs each: the orbit's pages a frame 404 → 169, the shadow passes 2.65-2.77 → 2.38-2.44 ms; the demo's
  499 → 144, 1.17-1.26 → 1.05-1.07 ms; the square's 144 → 113 (its passes within their spread). The cascades alone on
  the orbit: 1.86-2.09 ms — still cheaper there. Pictures of the orbit with every frame drawn: at the floor of two runs
  of one configuration, but for the fountain's spray and the chimneys' smoke (different in any two runs).
* lavapipe, the lab's views in turn with the ball swinging, sharp and soft: every picture the same pixels with and
  without; looking down after the near view 116 → 51 pages drawn a frame.
* The regression suite 48/48 exact (the map off).

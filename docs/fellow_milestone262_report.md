# FellowEngine — milestone 262 report (transparent surfaces ask for their shadow pages)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0403.

Decision 0396's open point: the virtual shadow map's pages are asked for by the depth pre-pass's pixels, and the
pre-pass holds no transparent surface. Glass, water and the blended edges of hair took the pages other pixels had asked
for, else a coarser level's — since milestone 260 the near band's, which holds the static casters alone.

* **The transparent pass marks its pages** (`shadows/virtual/mark_transparent`, on): its pixels mark the pages they
  look up (their level under the filter and the normal offset; the soft shadows' search level within the search
  radius) into the request buffer the mark pass fills, bound to the transparent pass (a placeholder elsewhere); the
  requests are read back after the transparent pass.
* lavapipe, `vsm_look.gd`'s new view `glass`: a glass shelf under a swaying box, the box above the view and the ground
  under the shelf's light column behind the camera — no opaque pixel asks for the pages of the box's shadow on the
  glass. With the marks the shadow whole; without, only its edge (`docs/showcase/vsm_transparent_m262.jpg`: with,
  without, the cascades alone).
* RTX, the square by day: the transparent pass 0.090 → 0.153 ms; GPU within the runs' spread. The showcase's pictures
  (the square, the osteria's door, the lab's slab over the ground) the same: their transparent surfaces lie over or in
  front of opaque ones that ask for the same pages (a page is a column across the light).
* The regression suite 48/48 exact (the map off).

On the way: the RTX hang of one image run (milestone 260) did not come back in three repeats under a time limit.
`climb_look.gd` prints the map's counts' means over the measured frames (`virtual shadows mean`), and `vsm_look.gd`
takes `--vsm=0` (the showcase has the map on).

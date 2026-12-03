# FellowEngine — milestone 309 report (omni lights' shadows through virtual maps)

Status: **FINAL** (2026-12-03). Branch `fellow/geometry`. Decision 0460. In the cloud only (lavapipe; the GPU not in use).

* **Omni lights get virtual maps too** (decision 0460, under milestone 308's `shadows/virtual/local_lights`, off): six a
  light, one for each face of its cube, each a 90° view with milestone 308's pages and mips; 32 maps a view now. The
  colour passes read the face of the light-space axis the point lies farthest along.
* **Against the atlas at 8192** (an omni light 3.2 m over a fence of 3 cm slats, a lattice of 2 cm bars and thin poles):
  the mean colour difference 13.9 → 3.9 (the lattice), 5.5 → 1.9 (the fence), 5.0 → 2.4 (poles' shadows crossing the
  cube's faces — no seam). In a wide view, slats smaller than the mip's texels alias where the 8192 reference is finer
  (1.0 → 1.3: a little worse than stock's blur there).
* **Tried and rejected**: the sun's map's box filter two texels wide in place of the bilinear comparison — further from the
  reference in every view.
* **Cost seen on the CPU**: the scene cull's update 0.31 ms at rest for an omni light's six maps on this CPU (every map's
  table rebuilt and the instances' boxes projected each frame) — to trim before this goes on by default.

## Checks

* Lavapipe, `benchmarks/tools/spot_vsm/ --omni=1`: four views (wide, the fence, the lattice, the faces' seam) in three
  arms; the counters at frame 60 (still drawing as the casters settle) and 150 (none drawn).
* The image regression suite with the release template: 59 of 59 as their goldens (`gi_cover` within its known one
  level), `vsm_local/pos_cache` blessed after a look (its omni lights' shadow edges sharper, 2 % of the pixels).
* `ProjectSettings.xml` regenerated, valid against `class.xsd`.

## Next

1. Sized lights' soft shadows through the pages (the osteria's chandelier keeps the atlas until then).
2. The scene cull's update: tables and boxes only where something changed.
3. Job m306a on the RTX when the GPU may be used.

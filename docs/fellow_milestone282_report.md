# FellowEngine — milestone 282 report (grass blades from the strand rasterizer)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0422. Run on lavapipe alone (no GPU).

* The other half of the question that started milestone 278 (a strand renderer for grass or hair): the hair's strand
  rasterizer draws grass now. `FellowTerrainFoliage.strand_range` (0: off): within it each instance of the kind is a
  tuft of `strand_blades` blades made on the GPU from the instance (its root on the ground, its up, its scale, a seed):
  roots in a disc, heights, leans, a quadratic curve, 4 segments, swaying in the scene's `FellowWind3D` (motion vectors
  from the last frame's time). Drawn and lit as hair strands: every light and shadow, the sky, the fog, the depth.
* The meshes come in, dithered, over the range's last fifth (at most 4 m) and cast the shadows within it (a second,
  shadows-only instance of the cell's MultiMesh). Grass sets beyond their range are skipped on the CPU.
* `terrain_check.gd --foliage=1 --grass_strands=20`: the view 1.5 m over the grass shows tufts of thin curved blades
  up to 16-20 m and the meshes beyond; the terrain's other views as before. Figure `docs/showcase/grass_strands_m282.jpg`.
* The regression suite: 49 of 49 exact (no scene of it has grass blades: a terrain's cells are made on worker threads).
* Next: the RTX's time for the hair and the grass; the showcase's meadow with `strand_range`.

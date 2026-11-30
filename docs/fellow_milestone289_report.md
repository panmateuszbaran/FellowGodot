# FellowEngine — milestone 289 report (the strands' dense tiles shared)

Status: **FINAL** (2026-11-30). Branch `fellow/geometry`. Decision 0429. The RTX 5070 Ti laptop at 1080p and lavapipe.

* Decision 0428's tiles left hair seen as a group slow: its segments fall in a few dozen tiles of thousands, a
  workgroup each. Now a tile with more than `rendering/fellow/strands/tile_chunk` (2048) entries is rasterized by a
  workgroup a chunk of them, their shared-memory nearest depths and sums merged into the accumulation with atomics
  (two indirect dispatches, sized by the bins' scan). The same integer sums: the same picture bit for bit (lavapipe;
  also with 64-entry chunks, every tile dense).
* The chunk tried at 512-8192 on the RTX: 2048 best. Four heads as a group 2.5 → 2.14 ms of frame (the ribbons 1.88);
  close up 2.8 (the ribbons 2.0), the meadow 1.98 (its meshes 0.85).
* Tried and rejected: the bins taking four segments of a strand an invocation, a run in one tile entered with one
  atomic — slower (the counters' contention was not the cost).
* The bins' timestamps split (`Bin`, `Bin Scan`, `Bin Scatter`) and `Dense Tiles`.
* The regression suite: 49 of 49 exact.

## Next

1. Close up, the tiles' own work: every segment rasterized twice (the nearest depth, then the sums) — a coarser first
   pass, or the nearest depth from fewer of them.
2. The bins (0.5 ms close up and as a group): the segments' tiles found once (the count's results kept for the scatter).

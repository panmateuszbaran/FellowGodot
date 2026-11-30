# FellowEngine — milestone 288 report (the strands on the RTX, rasterized a tile at a time)

Status: **FINAL** (2026-11-30). Branch `fellow/geometry`. Decision 0428. The RTX 5070 Ti laptop at 1080p and lavapipe.

* With the GPU back (the owner: "kontynuuj z GPU"), the strand rasterizer of milestones 278-283 was timed at last —
  `bench/strands_bench.gd`, alternating with what it replaces: four heads of 10 000 strands close up 5.8-6.2 ms of
  frame against the ribbons' 2.0, as a group 2.6 against 1.9, a meadow's blades 2.1 against its meshes' 0.85.
* The strand rasterizer's passes now carry their own timestamps (`FellowEngine Strands Points`, `Bin`, `Tiles`,
  `Depth`, `Accumulate`, `Composite`, `Depth Write`). Close up the accumulation took 4.1 ms of 5.4.
* **A points pass**: each strand point placed, lit and moved once, the segments reading their two points (before,
  every point was lit twice and the guides evaluated four times a segment). The points cost 0.16 ms; the accumulation
  stayed 4.3 ms — the lighting was not what cost; its seven global atomic sums a covered pixel were.
* **Tried and rejected**: each pixel's light from its nearest strand alone (two words a pixel instead of seven sums) —
  blotchy and grainy hair on lavapipe.
* **Tiles** (`rendering/fellow/strands/tiled`, on): the segments binned into 16 × 16 pixel tiles, each tile's
  rasterized by one workgroup in shared memory (the nearest depth, then the coverage and light) and written out once.
  The same picture bit for bit (lavapipe, `hair_check.gd`'s five views tiled against untiled). Close up the strand
  passes 2.0 ms instead of 5.2 and the frame 2.7 ms (ribbons 2.0); as a group no gain (dense tiles, contended bins); the
  meadow 1.9-2.0 ms (untiled 2.2-2.3).
* The ribbons and the meshes stay the defaults (the strands still 1.3-1.35 times their frame, the blades 2.3 times the
  meshes'); strands where hair is seen close.
* On the RTX too: `hair_light_check.gd` as on lavapipe (decision 0427); the showcase's people with strands at 1080p —
  at the cast's 6 m the same as their cards.
* The regression suite: `hair_strands` blessed (30 pixels one level apart: the points' half-float fades and motion);
  the other 48 exact; the release template's hair pictures the editor build's.

## Next

1. The strands' bins: a workgroup's segments counted in shared memory before the tiles' global counters; dense
   tiles' lists split across workgroups (the group view's 1 ms).
2. Then whether the strands can be the hair's default close up (the ribbons beyond `lod_distance`).

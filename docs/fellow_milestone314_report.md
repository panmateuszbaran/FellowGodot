# FellowEngine — milestone 314 report (the local virtual maps: the soft filter under TAA, the render thread)

Status: **FINAL** (2026-12-04). Branch `fellow/geometry`. Decisions 0465, 0466. In the cloud (lavapipe); the owner, in the
morning: on without the GPU for now.

Milestone 312 brought the osteria through the local virtual maps to 11.1-12.4 ms on the RTX against 8.7-9.5 through the
atlas, and left three costs: a sized light's lookup (2.2 ms of the opaque pass), the maps' shadow passes (0.6 ms), the
render thread (0.7 ms). This milestone took on the first and the third.

* **The soft filter under TAA** (decision 0465): every other filter tap where the view has a temporal filter — the
  rotation turns every frame — as decision 0410 did for the sun's map. Against the 64-light reference with TAA on
  lavapipe: the lattice 1.28 → 1.25 levels, the fence 1.67 → 1.79; without TAA the same pixels. Its time on the RTX
  is still to measure.
* **Rejected**: the blocker search shared by pixel quads (decision 0400's way): four taps a pixel are too few for a thin
  caster's blockers — the fence's penumbrae speckled, 2.29 → 3.58 levels from the reference.
* **The render thread** (decision 0466): the scene cull's update timed by sections in a lab of a sized omni light, 14
  people swaying round its foot and 400 boxes bobbing far off. Every dynamic caster had been projected into every face,
  rectangles marked page by page on every mip, the last frame's casters rebuilt into a hash map, the tables copied
  twice and compared. Now: resident pages as bits per row, a caster tested against each light's sphere before its
  faces, the tables read in place with a version and the range that changed. 207-237 → 59-82 µs a frame; the same
  pictures.

## Checks

* Lavapipe: the lab (`benchmarks/tools/spot_vsm/`; new `--taa`, `--halftaps`, `--crowd`, `--far`) against the build
  before and against the 64-light reference.
* The image regression suite with the release template: 63 of 63 as their goldens.

## Next

1. On the RTX when it may be used: the osteria's opaque pass with half the filter's taps (decision 0465) and its render
   thread (decision 0466).
2. The maps' shadow passes (0.6 ms more than the atlas's in the osteria): the people's pages made again every frame.
3. The atlas left undrawn for lights the maps serve.

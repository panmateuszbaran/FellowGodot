# 0542 — the terrain's grass blades on Mobile

Status: **KEEP** · Branch `fellow/geometry` · Code: `modules/fellow_world/fellow_terrain_3d.cpp` (when a foliage kind
gets blades; a configuration warning) · Check: the `blades` scene (new) on Forward+ and Mobile, a grass scene against
its meshes-only picture, the regression suite

## Problem

`FellowTerrainFoliage.strand_range` (decision 0422) draws a kind's instances near the camera as tufts of grass blades,
with FellowEngine's strand rasterizer. The kind's meshes are hidden within that range by their per-instance range
(decision 0122), and come in over the last fifth of it.

Two things kept the blades to Forward+. Milestone 382 (decision 0539) brought the strand rasterizer to Mobile for
`FellowHair3D`. Milestone 384 (decision 0541) brought the instance ranges to Mobile. The terrain still asked for the
Forward+ renderer by name, so on Mobile a kind with blades drew its meshes instead.

## Change

* **When a kind gets blades.** It needs a renderer that applies the instance ranges, `Fellow::instance_ranges()`:
  Forward+ with MultiMesh culling, or Mobile. Before, it needed Forward+ by name.
  * On Mobile the blades are drawn.
  * Forward+ with MultiMesh culling off now draws the meshes. Before, it drew the blades with every mesh over them, the
    fault decision 0539 found on Mobile.
* **The band.** Mobile has no dithered fades, so the meshes switch on at the middle of the band where the blades thin
  out (`strand_range` minus half the band), as decision 0541's ranges end.
* **A configuration warning.** A kind with a `strand_range` on a renderer without instance ranges (Compatibility, or
  Forward+ without MultiMesh culling) gets a configuration warning: its meshes are drawn instead.

## Measurements

On lavapipe.

**A grass scene.** 128 m of flat terrain, one kind of 0.3 m boxes standing for grass (3 a square metre), blades within
12 m, the boxes on to 30 m. The picture is 640 × 360; the values are against Forward+'s picture.

| Mobile | levels, mean | pixels more than 16 levels off |
|---|---:|---:|
| milestone 384 (the meshes, no blades) | 2.695 | 22 280 |
| this change | **0.650** | **451** |

On Mobile the boxes near the camera are gone and the blades stand in their place, as on Forward+.

**The suite.**
* `blades` (new: the same kind on a sunlit terrain) is blessed for Forward+ and Mobile, and renders the same picture
  again on each.
* Mobile against Forward+: 2.07 levels, 284 pixels. Most of it is the bare ground's shading (rings of 1-3 levels),
  which stock's two renderers draw differently.
* `fellow_agent.py check`: the warning is given on Compatibility and not on Mobile.
* The whole suite: 95 scenes, 93 identical, the two `gi_cover` pictures 1 level off in 0.08 % and 0.7 % of their pixels,
  within their known tolerance; 24 minutes.

## Decision

KEEP. A renderer that cannot hide the meshes within the blades' range no longer draws the blades over them; one that
can draws them.

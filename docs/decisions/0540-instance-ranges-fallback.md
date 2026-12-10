# 0540 — instance ranges on renderers without MultiMesh culling: the nodes fall back

Status: **KEEP** · Branch `fellow/geometry` · Code: `servers/rendering/fellow_settings.h` (`Fellow::instance_ranges()`),
`modules/fellow_world/fellow_terrain_3d.cpp` (foliage impostors; a cell's visibility range), `fellow_hlod_3d.{h,cpp}`
(instanced proxies and impostors; a configuration warning) · Check: a node check on Mobile, Compatibility and Forward+
(below), the regression suite

## Problem

FellowEngine's Forward+ culls a MultiMesh's instances one by one on the GPU (decision 0034). With that it applies each
instance's range, set through `RenderingServer.fellow_instance_set_instance_range()` (decision 0122). Two nodes hand
instances over by range:
* `FellowTerrain3D`'s foliage draws the meshes up to a distance and the impostors from it, and ends each instance at
  its kind's range;
* `FellowHLOD3D`'s instanced proxies draw a repeated mesh's instances only beyond the HLOD distance (each original up to
  it), and its impostors beyond theirs.

The Mobile and Compatibility renderers draw every instance of a MultiMesh in view. Measuring all 43 regression scenes
on both renderers (milestone 383) left these out, but the terrain check showed them:
* **Impostors near the camera.** A foliage kind with impostors drew its impostor quads at every distance, over the
  meshes near the camera.
* **Proxies twice.** An HLOD's instanced proxies drew their instances near the camera too, on top of the original
  meshes: the same picture at twice the cost.
* **Foliage past its range.** The foliage ran on past its range to the edge of the cells around the camera.

The nodes did not know: they asked whether `rendering/fellow/geometry/multimesh_culling` is on, which it is by default
on every renderer.

## Change

* **`Fellow::instance_ranges()`**: MultiMesh culling is on and the renderer is not Mobile or Compatibility. Headless
  runs (the dummy renderer) keep Forward+'s choices, so that what a build bakes there is what Forward+ draws.
* **The terrain's foliage impostors** need it. Without it no impostor instances are made; the meshes are drawn up to
  the range, as the configuration warning (now naming the renderer) says.
* **A foliage cell** on such a renderer ends whole at its kind's range plus one cell's side, through Godot's own
  visibility range, measured from the cell's box centre. A cell is kept while some of its instances may be in range,
  and cells beyond that are not drawn. The terrain already frees cells farther than 1.15 × the range.
* **`FellowHLOD3D`**: instanced proxies and impostors need it. Otherwise every mesh is merged per cell, the path that
  works with Godot's visibility ranges everywhere. A new configuration warning says so on Mobile and Compatibility, and
  when MultiMesh culling is off.
* Forward+ is unchanged.

## Measurements

A node check (the cloud container, lavapipe and llvmpipe): a `FellowHLOD3D` over 64 copies of a box (instanced proxies
on, distance 10 m), and a 65 × 65 terrain with one foliage kind whose impostor (a quad) starts at 15 m of its 40 m
range. Each renderer's build after 60 frames:

| renderer | the HLOD's instanced proxies (members) | its merged proxies (members) | the foliage's instances | their impostor instances | configuration warnings (HLOD) |
|---|---|---|---|---|---|
| Forward+ | 1 (64) | 0 | 2 720 | 2 720 | 0 |
| Mobile, before | 1 (64), all drawn near the camera too | 0 | 2 720 | 2 720, all drawn near the camera too | — |
| Mobile, after | 0 | 1 (64) | 2 720 | 0 | 1 |
| Compatibility, after | 0 | 1 (64) | 2 720 | 0 | — |
| headless | 1 (64) | 0 | 2 720 | 2 720 | — |

(The "before" row is what the code did: the same choices as Forward+'s, with nothing to apply the ranges.)

* **Forward+'s images are exact.** The whole suite passes (90 scenes, 89 identical, `base/gi_cover` 1 level off in 0.08
  % of its pixels, within its known tolerance; 21 minutes).
* **The foliage's range.** The cell's visibility range was not measured in pictures: the terrain check builds its
  cells on worker threads, so two runs of one build differ (Forward+ against itself: 17 levels mean in its low view,
  where one run had drawn no foliage yet). The rule follows from the cells' size and Godot's documented measure.

## Decision

KEEP. The proper fix is a GPU culling pass on Mobile, as Forward+ has: it would bring per-instance ranges, fades, the
terrain's grass blades (decision 0539) and the instanced proxies back there. That is a renderer port of its own. Until
then the nodes stop asking Mobile and Compatibility for what they cannot do.

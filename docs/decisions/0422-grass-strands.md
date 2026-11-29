# 0422 — Grass blades near the camera drawn by the strand rasterizer

Status: **KEEP as an option** (`FellowTerrainFoliage.strand_range`, 0 by default) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/effects/fellow_strands.glsl` (a set's blades made from its tufts:
`strand_ref()`, `strand_at()`), `effects/fellow_strands.{h,cpp}` (`set_grass()`, `set_grass_wind()`,
`set_grass_visible()`; a grass set beyond its range from the camera skipped), `modules/fellow_world/fellow_terrain_3d.*`
(`FellowTerrainFoliage`'s `strand_*` properties; a cell's instances as tufts, its meshes' ranges) · Check:
`bench/terrain_check.gd --foliage=1 --grass_strands=20 [--grass_shadows=0] [--wind=6] --frames=60` on lavapipe

## Problem

Asked whether FellowEngine had a strand renderer for grass: its grass is `FellowTerrainFoliage`'s meshes (cards or clumps)
instanced in cells. Decision 0418's rasterizer draws hair strands with their coverage; grass blades near the camera are
the same kind of thing — many thin curved lines whose coverage matters more than their geometry.

## Change

* `FellowTerrainFoliage.strand_range` (0: off; Forward+ only): within that distance of the camera each instance of the
  kind is a tuft of `strand_blades` blades drawn by `FellowStrands`. A cell, when it is made, sends its instances as
  tufts (root on the ground — the mesh's `sink` taken back —, up along the instance's Y axis, scale, a seed; 32 bytes
  each) to a grass set of its own; the blades are made on the GPU from them: roots in a disc of `strand_spread`,
  heights of 55-100 % of `strand_height`, a lean out of the tuft (`strand_lean`), a quadratic curve, `strand_width` at
  the root thinning to a third, 4 segments; swaying in the scene's `FellowWind3D` at the camera (`strand_sway` metres
  at the tip per m/s, a gust of two sines with each blade's phase; the last frame's time gives the motion vectors).
* They are drawn and lit as hair strands (every light and its shadows, the sky, the fog, the depth where they cover a
  pixel), with grass's colours (`strand_root_color`, `strand_tip_color`) and duller highlights, more light through.
* Over the last fifth of the range (at most 4 m) the blades thin out and the meshes come in, dithered (the instance
  range's margin, decision 0257); within it the meshes only cast the shadows (a second instance of the cell's MultiMesh,
  shadows only, up to there).
* A grass set farther from the camera than its range is skipped on the CPU; each blade beyond it in the shader.

## Checks (lavapipe, 960 × 540, `terrain_check.gd`, a 513 × 513 terrain, grass of 2 tufts a m², 32 blades a tuft)

* The view 1.5 m over the grass (`--grass_strands=20`): tufts of thin curved blades within 16-20 m, the meshes (the
  check's boxes) beyond (figure: `docs/showcase/grass_strands_m282.jpg`, the meshes alone above). The first try gave
  12 blades of 3 mm a tuft: barely visible; the defaults are now 32 of 4 mm.
* The terrain's other views and statistics as before (`TERRAIN_CHECK`: no cracks added, the same instance counts).
* The regression suite: no scene of it has grass blades (a terrain's cells are made on worker threads, so a capture of
  them would not be exact); 49 of 49 exact.

## Limits

* The tufts keep the world positions they were sent with: a terrain moved after its cells are made leaves its blades.
* The wind is the one at the camera for every blade (sway and gusts, not the wind field's variation over the meadow).
* GPU time not measured (no GPU this milestone).

## Decision

KEEP as an option: grass near the camera as real blades with their coverage, from the same scattering as the meshes.

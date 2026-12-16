# 0600 — Compatibility's decals stacked in Forward+'s order

Status: **KEEP** (`shading/compatibility_decals`, off, start-up: a fix of its order) · Branch `fellow/geometry` · Code:
`drivers/gles3/rasterizer_scene_gles3.cpp` (`_fellow_decals_instance()`).

Check: the regression suite's Compatibility groups with `decals`.

## Problem

Milestone 439 found Mobile drawing a different decal on top where two decals overlap, and took Mobile's decals from
Forward+'s clusters. The gap measurement after milestone 441 showed the same spot in Compatibility's `decals`, 0.73
levels from Forward+: where the blue and pink decals overlap, Compatibility drew the blue one on top.

Decision 0560 gives each Compatibility draw up to 8 decals, as indices into the frame's decals sorted nearest first.
It applies them in that order, nearest first, so the farthest is drawn last, on top. Its comment said this was "as the
other renderers' cluster loop". It is not: the RenderingDevice renderers sort their decal buffer nearest first too, but
walk a cluster from the highest index down (`findMSB`), so the nearest decal is drawn last, on top.

## Change

A draw's decals are still the 8 nearest. They are now applied farthest first, so the nearest is drawn on top, as on
Forward+ and Mobile. Without `rendering/fellow/shading/compatibility_decals`, Compatibility draws no decals, as stock.

## Measurements

Every base scene on Compatibility (llvmpipe, every Compatibility option) against Forward+'s goldens, levels mean
(pixels more than 16 levels off):

| scene | before | with this change |
|---|---:|---:|
| `decals` | 0.726 (1 556) | **0.364** (593) |

* **The other base scenes** have at most one decal on a surface, so the order does not change them.
* **Every Compatibility group of the suite** (183 pictures in 35 groups) was rendered against its golden with the
  change. Only the three `decals` pictures differ: `compatibility_decals`, `compatibility_decals_units` and
  `compatibility_linear_materials`. They were re-blessed.
* **Compatibility's mean without the GI scenes** goes from 0.575 to 0.569 levels.

What is left in `decals` is a thin line along each decal's edges. It is in how its textures are sampled there, not in
the order.

No cost: the same decals, in the other order.

The suite: 318 of 319 scenes identical to their goldens (the three `decals` pictures of the Compatibility groups
re-blessed) and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged;
the release template's pictures identical to the editor build's; no errors; 108 minutes.

## Decision

KEEP: it is a fix of decision 0560's order, under its option.

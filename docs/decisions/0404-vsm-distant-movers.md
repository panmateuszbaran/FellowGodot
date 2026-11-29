# 0404 — Distant moving casters' virtual shadow map pages made again less often

Status: **REJECT** (taken out) · Branch `fellow/geometry` · Code (taken out): `servers/rendering/renderer_scene_cull.cpp`
(`_fellow_vsm_update`'s dynamic casters), the setting `rendering/fellow/shadows/virtual/mover_interval_distance` · Kept:
the map's statistics `shadows_virtual_movers`, `_drawn_new`, `_drawn_static`, `_drawn_dyn_fine`/`_mid`/`_coarse`,
`_static_draws`, `_dynamic_draws`; `climb_look.gd`'s means of them over the measured frames · Check: `climb_look.gd` on
the RTX at 1080p, the square by day with its crowd, the demo, the hay cart's orbit at 90°/s

## Problem

A page under a dynamic caster (a walking person, an animated mesh) is made again every frame (decision 0396): its static
layer copied, the dynamic casters over it drawn. Decision 0401 had put the fast orbit's cost (GPU 11.90-12.63 ms with
the map, 10.45-11.39 ms with the cascades alone) on those pages, and the demo draws about 500 pages a frame.

## Tried

A dynamic caster farther across the light from the camera than `mover_interval_distance` had its pages made again one
frame in 2, farther than twice that one frame in 4, staggered by caster; held, its pages kept its last pose (a page made
again for another caster drew it as it was) and its box stayed the one last marked, so its old shadow was cleared when
it next was. On the RTX (two runs each, alternating):

| view | distance | casters held a frame | pages drawn a frame | shadow passes | GPU |
|---|---|---|---|---|---|
| the square by day | 0 (every frame) | 0 | 143.9 | 1.83 ms | 10.27-10.55 ms |
| | 10 m | 168 | 110.7 | 1.79-1.81 ms | 10.20-10.44 ms |
| | 20 m | 68 | 143.4 | 1.74-1.78 ms | 10.10-10.38 ms |
| the demo | 0 | 0 | 498.7 | 1.16-1.24 ms | 7.79-8.45 ms |
| | 15 m | 152 | 498.5 | 1.15-1.26 ms | 7.73-8.59 ms |
| the orbit | 0 | 0 | 404.2 | 2.46-2.76 ms | 11.50-12.59 ms |
| | 15 m | 108 | 397.3 | 2.46-2.77 ms | 11.48-12.75 ms |

The distant casters' pages are few (each has only a coarse level's pages resident): holding a hundred and fifty of them
saves nothing in the demo and 7 pages of 404 in the orbit; on the square a quarter of the pages, and no time.

## Decision

REJECT: no frame is faster. The pages the orbit and the demo make again are under the people near the camera, most of
them on the finest levels and no longer looked at — decision 0405.

# 0462 — The local virtual maps' scene cull update: nothing over a map at rest

Status: **KEEP** (under decision 0459's option `rendering/fellow/shadows/virtual/local_lights`, off; the same pictures) ·
Branch `fellow/geometry` · Code: `servers/rendering/renderer_scene_cull.*` (`_fellow_vsm_local_update()`, the maps' state),
`servers/rendering/renderer_rd/effects/fellow_virtual_shadow.*` and `forward_clustered/render_forward_clustered.*` (a table
uploaded when it changed) · Check: `benchmarks/tools/spot_vsm/`'s counters (`update_usec`) on lavapipe's CPU, the same
pictures; the regression suite

## Problem

Decisions 0459-0461 took the virtual maps' update the simple way: every frame it projected every caster's box into
every map, walked every page of every map (5 461 a map: the requests, the allocation, the pages to draw, the passes'
regions, the table) and uploaded every table. An omni light's six maps cost 0.2-0.25 ms of the render thread at rest,
0.23-0.38 ms with a ball moving through its light (the cloud's CPU), for nothing changed.

## Change

The map's state keeps counts as its pages change: the pages the latest requests asked for that are not resident, the
resident pages to draw, the resident pages. So a map at rest is not walked: the requests' bits are read a word at a time
(skipping empty words), the allocation looks only at maps with pages missing, the passes and the table only at maps with
pages to draw now or drawn last frame (whose bit goes) or a page evicted. Casters' boxes are projected into the maps
every frame only for the dynamic casters (whose pages are drawn again); the others only into maps with pages to draw. The
dynamic casters' boxes of last frame are a list, not a map. The renderer uploads a map's table only where it differs from
the one the buffer holds for the same view.

## Measurements

Lavapipe's CPU (the cloud's), the scene cull's update of the maps (`shadows_virtual_local_update_usec`), single frames
after 150-200 frames, three runs:

| | before | **after** |
|---|---|---|
| an omni light's six maps, at rest | 198-249 µs | **48-52 µs** |
| a spot light's map, at rest | 47-77 µs | **18-22 µs** |
| the omni light with a ball moving through it (25 pages drawn a frame) | 234-379 µs | **90-103 µs** |

The pictures the same (0 levels: the lab's lattice view, the suite's `vsm_local` group).

## Decision

KEEP: what is left at rest is the frame's set-up (the maps' matrices, the tables' copies) — the render thread's cost now
follows what changes.

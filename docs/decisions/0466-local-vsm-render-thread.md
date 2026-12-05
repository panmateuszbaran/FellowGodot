# 0466 — The local virtual maps on the render thread: resident pages by bits, lights before faces, tables in place

Status: **KEEP** (under decision 0459's option `rendering/fellow/shadows/virtual/local_lights`, off; the same pictures) ·
Branch `fellow/geometry` · Code: `servers/rendering/renderer_scene_cull.*` (`_fellow_vsm_local_update()`: the maps'
resident rows, the lights' spheres, the last frame's dynamic casters as a list, the tables' versions and changed
ranges), `servers/rendering/fellow_virtual_shadow.h` (`VSMLocalMap`'s table read in place),
`forward_clustered/render_forward_clustered.*` (`_fellow_vsm_local_begin()`: no copies, no comparisons) · Check:
`benchmarks/tools/spot_vsm/` (`--crowd=N`, `--far=N`; with `--perf` the maps' update and the render thread's time
averaged) on lavapipe's CPU against the build before, the same pictures; the regression suite

## Problem

Job m312h (decision 0463): in the osteria through the local maps the render thread took 4.51 ms a frame against 3.83
through the atlas, 0.42 ms of it the scene cull's update of the chandelier's six maps (`local_update_usec`), with 158
of its dynamic casters in them (the room's people) and 437 in the scene. The cloud's lab reproduces it: an omni light
with a size, 14 people-sized boxes swaying round its foot and 400 small boxes bobbing 30-60 m away (`--crowd=14
--far=400`): 207-240 µs a frame. Timed by sections (instrumentation not kept): every dynamic caster in the scene projected
into all six faces (most out of the light's range); a rectangle marked page by page on every mip — a person near the
light covers hundreds of mip-0 pages, a few of them resident; the last frame's casters rebuilt into a hash map every
frame; each map's 21 KB table copied into the frame, then again by the renderer, which compared it entry by entry with
the copy it had uploaded.

## Change

* **Resident pages as bits**: each map keeps a 64-bit word per row of a mip's pages (127 rows), set and cleared as pages
  are allocated and evicted; marking a rectangle walks the resident pages under it alone.
* **Lights before faces**: a dynamic caster's box is tested once against each light's sphere before any of its maps (an
  omni light's six) is projected into; only casters in a map are remembered as dynamic for the next frame's test (one
  that left every light's range has its old pages' static layers drawn again — rare, and correct).
* **The last frame's dynamic casters** as a list (the frame's own, moved), not a hash map rebuilt.
* **Tables in place**: the frame points at the scene cull's own tables, each with a version (the map's frames) and the
  range of entries that differ from the version before. The renderer uploads that range when its buffer holds the
  version before for the same map and view, else the whole table; it copies a table only to mask it (a pool made
  again).

## Measurements

Lavapipe's CPU (the cloud's two cores, shared with the CPU rasterizer: noisy), 960 × 540, the lab after 150 frames, the
update's mean over 60 frames, three runs alternating with the build before:

| | before | **after** |
|---|---|---|
| a sized omni light, 14 people swaying round its foot, 400 boxes bobbing far off | 207-237 µs | **59-82 µs** |
| an omni light at rest (the lattice) | 83-88 µs | **18-75 µs** |
| a spot light at rest | 24-34 µs | **18-21 µs** |

The render thread's whole time in the first case 1.50-1.62 → 1.30-1.57 ms (the rasterizer's threads share the cores).
The pictures the same pixels: the crowd, the ball circling through a spot light and through a sized omni light, a sized
spot light over the fence. The image regression suite with the release template: 63 of 63 as their goldens.

RTX (job m323a, milestone 323): the osteria inside at 1080p through the local maps, three runs a build interleaved: the
maps' update (`local_update_usec`) 352-428 → **77-115 µs**, the render thread **4.48 → 4.17 ms** a frame (through the
atlas 3.53 and 3.55).

## Decision

KEEP: the same pictures for a third of the update, and the renderer no longer copies and compares 131 KB of tables a
frame.

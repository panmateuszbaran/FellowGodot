# 0463 — The local virtual maps' static layers kept apart from their dynamic casters

Status: **KEEP** (under decision 0459's option `rendering/fellow/shadows/virtual/local_lights`, off; the pictures the same
but for a texel's rounding where a pass's rectangle differs) · Branch `fellow/geometry` · Code:
`servers/rendering/fellow_virtual_shadow.h` (`VSMLocalFrame::copy_pages`, its passes' kind), `servers/rendering/renderer_scene_cull.*`
(`_fellow_vsm_local_update()`: the pages' static layers, the pages made again, a light's moves),
`servers/rendering/renderer_rd/effects/fellow_virtual_shadow.*` (a copy list of the local maps' own, tables uploaded by
the range that changed), `forward_clustered/render_forward_clustered.*` (the static pool, the copy between the static
and the dynamic passes), `scene_forward_clustered.glsl` (the pass's kind; `fellow_vsm_local_bilinear()`'s gather) ·
Check: `benchmarks/tools/spot_vsm/` (`--orbit=1`, `--movelight=1`, `--perf=N`) on lavapipe against milestone 311's
build; the regression suite; job m312c on the RTX

## Problem

Job m306b put the osteria through the local virtual maps on the RTX (1080p, inside, the chandelier sized 0.42 m): the
GPU's frame **47.4 ms** against 8.65 ms through the atlas. Its counters: of 303 resident pages 253 drawn every frame in
25 passes of 2544 draws, and 1.27 ms of the render thread in the maps' update. The room's fourteen people (skinned:
dynamic casters) stand under the chandelier, and decision 0459 drew a page under a dynamic caster again with every
caster over it — the walls, floor, tables and benches rasterized into regions of up to 2048 × 2048 texels, an atomic
max a fragment, every frame. The sun's map had the same problem before milestone 256 and solved it with a static layer
per page (decision 0396).

Job m312b timed the spot/omni lab at 1080p (three runs, the medians): a hard spot light 0.276 ms through the atlas,
0.456 ms through its map; sized, 0.358 → 2.21 ms; an omni light 0.332 → 0.535 ms, sized 0.487 → 2.44 ms — the soft
filter's 16 bilinear taps, each four texels and four lookups of the page table.

The osteria's fire light follows its flames (`FellowGasVolume3D` eases it towards their centre every frame): its six
maps started over every frame, their pages never drawn (the requests read back are for maps already gone) — the atlas
anyway, at 0.2 ms of the render thread on lavapipe's CPU for nothing.

## Change

* **Static layers and pages read**, as the sun's map: the local maps get a second pool (`fellow_vsm_local/pool_static`,
  the same size: 64 MB more at the default 4096 texels; storage only), a physical page the same place in both. A page's
  static layer holds its static casters and is drawn when the page is new, when a static caster over it changed or left,
  or when a caster over it stopped being dynamic. Its page read (the one looked up) is made again whenever its static
  layer was drawn and every frame a dynamic caster covers it now or covered it last frame: the static layer copied
  (compute), the dynamic casters drawn over it. Each frame: the static layers to draw emptied, the static passes (static
  casters only, at most 160), the copy, the dynamic passes (one per 16 × 16 region of pages made again, the dynamic
  casters only; 240 passes in all). A page's table entry carries the bit of the kind of pass that draws it this frame
  (the pass's buffer names it); the scene cull keeps the entries it set and clears only them next frame, and projects
  the static casters only for maps with static layers to draw.
* **The filter's texels gathered**: a bilinear footprint inside one page (all but a page's last row and column) is one
  table lookup and one `textureGather` instead of four of each — the same texels, the same picture.
* **Tables by range**: a map's table is uploaded from the first entry that differs from the one the buffer holds to the
  last, not whole.
* **A moving light keeps the atlas**: a light that moved two frames in a row is left without maps until it has been
  still for 4 frames (its slots for the others). Its pictures do not change: its maps could not get pages while it
  moved.

## Measurements

Lavapipe (the cloud's CPU), 960 × 540, the lab after 130-150 frames, against milestone 311's build (single frames):

| | before: draws a frame · update | **after** |
|---|---|---|
| a spot light, a ball circling through it (the wide view) | 61 · 50 µs | **1 · 30 µs** |
| an omni light, sized, the ball circling (the lattice) | 143 · 73 µs | **1 · 68 µs** |
| an omni light wandering 3 cm a frame (`--movelight`) | 0 · 218 µs | **0 · 2 µs** |

Pictures (lavapipe): still scenes the same pixels (the lattice, hard and sized); with the ball circling, a few pixels
of the lattice's shadow a texel off (9 and 15 pixels of 518 400) — a page drawn in a pass whose rectangle differs
(the static layers' pass no longer spans the ball's pages) rasterizes a bar's edge a texel the other way; the sized
omni light with the ball the same pixels. The image regression suite: 60 of 60 (`gi_cover` within its level).

RTX: _job m312c, below_.

## Decision

KEEP.

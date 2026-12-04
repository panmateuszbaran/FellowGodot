# 0463 — The local virtual maps' cost: static layers, no atomics in the colour passes

Status: **KEEP** (under decision 0459's option `rendering/fellow/shadows/virtual/local_lights`, off; the pictures the same
but for a texel's rounding where a pass's rectangle differs; new: `shadows/virtual/local_dynamic_region`, 16) · Branch
`fellow/geometry` · Code: `servers/rendering/fellow_virtual_shadow.h` (`VSMLocalFrame::copy_pages`, the passes' kind),
`servers/rendering/renderer_scene_cull.*` (`_fellow_vsm_local_update()`: the pages' static layers, the pages made
again, a light's moves), `servers/rendering/renderer_rd/effects/fellow_virtual_shadow.*` (the local maps' copy list,
tables uploaded by the range that changed) and `shaders/effects/fellow_virtual_shadow.glsl` (`MODE_MARK_LOCAL`: the soft
filter's pages), `forward_clustered/render_forward_clustered.*` (the static pool, the copy between the static and the
dynamic passes, scene shader experiments 23-24), `scene_forward_clustered.glsl` (the pass's kind;
`fellow_vsm_local_bilinear()`'s gather; no requests) · Check: `benchmarks/tools/spot_vsm/` (`--orbit=1`, `--movelight=1`,
`--region=N`, `--perf=N`) on lavapipe against milestone 311's build; the regression suite; jobs m312c-m312h on the RTX
(`showcase/tools/climb_look.gd --program=osteria --view=inside`, its `--passes=1`)

## Problem

Job m306b put the osteria through the local virtual maps on the RTX (1080p, inside, the chandelier sized 0.42 m): the
GPU's frame **47.4 ms** against 8.65 ms through the atlas. Its counters: of 303 resident pages 253 drawn every frame in
25 passes of 2544 draws, 1.27 ms of the render thread in the maps' update. The room's fourteen people (skinned: dynamic
casters) stand under the chandelier, and decision 0459 drew a page under a dynamic caster again with every caster over
it. The sun's map had the same problem before milestone 256 and solved it with a static layer per page (decision 0396).

Job m312b timed the spot/omni lab at 1080p (three runs, the medians): a hard spot light 0.276 ms through the atlas,
0.456 ms through its map; sized 0.358 → 2.21 ms; an omni light 0.332 → 0.535 ms, sized 0.487 → 2.44 ms.

The osteria's fire light follows its flames (`FellowGasVolume3D` eases it towards their centre every frame): its six
maps started over every frame, their pages never drawn (the requests read back are for maps already gone).

## Change

* **Static layers and pages read**, as the sun's map: the local maps get a second pool (`fellow_vsm_local/pool_static`,
  the same size: 64 MB more at the default 4096 texels; storage only), a physical page the same place in both. A page's
  static layer holds its static casters and is drawn when the page is new, when a static caster over it changed or left,
  or when a caster over it stopped being dynamic. Its page read (the one looked up) is made again whenever its static
  layer was drawn and every frame a dynamic caster covers it now or covered it last frame: the static layer copied
  (compute), the dynamic casters drawn over it. Each frame: the static layers to draw emptied, the static passes (static
  casters only, at most 160), the copy, the dynamic passes (the dynamic casters only, one per region of
  `local_dynamic_region` pages a side; 240 passes in all). A page's table entry carries the bit of the kind of pass that
  draws it this frame (the pass's buffer names it); the scene cull keeps the entries it set and clears only them next
  frame, and projects the static casters only for maps with static layers to draw.
* **No atomics in the colour passes.** Decision 0461's colour passes asked for the pages their soft filter missed with an
  atomic OR into the requests: a fragment shader with side effects loses its early depth test, so the opaque pass shaded
  every hidden fragment of every pipeline that had the lookup compiled in (the osteria's opaque pass 3.2 → 32 ms). The
  marking pass now asks for the filter's pages itself: the filter takes the mip whose texels are about a quarter of its
  radius, so at most 8 of them (the radius bounded by the blocker search's), and the pass marks the pages within 8
  texels and 2 of the receiver on every mip between the pixel's and the search's. The colour passes ask for none.
* **The filter's texels gathered**: a bilinear footprint inside one page (all but a page's last row and column) is one
  table lookup and one `textureGather` instead of four of each — the same texels, the same picture.
* **Tables by range**: a map's table is uploaded from the first entry that differs from the one the buffer holds to the
  last, not whole.
* **A moving light keeps the atlas**: a light that moved two frames in a row is left without maps until it has been
  still for 4 frames (its slots for the others). Its pictures do not change: its maps could not get pages while it
  moved.
* Diagnostics: scene shader experiments 23 (the lookup compiled but never run: the atlas) and 24 (its loops kept rolled).

## Measurements

Lavapipe (the cloud's CPU), 960 × 540, the lab after 130-150 frames, against milestone 311's build (single frames):

| | before: draws a frame · update | **after** |
|---|---|---|
| a spot light, a ball circling through it (the wide view) | 61 · 50 µs | **1 · 30 µs** |
| an omni light, sized, the ball circling (the lattice) | 143 · 73 µs | **1 · 68 µs** |
| an omni light wandering 3 cm a frame (`--movelight`) | 0 · 218 µs | **0 · 2 µs** |

Pictures (lavapipe): still scenes the same pixels (the lattice, hard and sized; with the marking pass asking for the
filter's pages instead of the colour passes, the sized spot and omni lights the same pixels with 7-15 % more pages
resident); with the ball circling, a few pixels of the lattice's shadow a texel off (9 and 15 pixels of 518 400) — a
page drawn in a pass whose rectangle differs (the static layers' pass no longer spans the ball's pages) rasterizes a
bar's edge a texel the other way; the sized omni light with the ball the same pixels. The image regression suite: 60 of
60 (`gi_cover` within its level) before the atomics went; after, the `vsm_local` group and four base scenes with the
template as their goldens (the whole suite again with milestone 313).

RTX 5070 Ti Laptop, the osteria inside at 1080p, the GPU's mean over 600 frames (`--perf=1`; the passes with
`profiling/pass_timestamps`, `--passes=1`), runs interleaved:

| job | through the atlas | through the virtual maps | the maps' counters |
|---|---|---|---|
| m306b (decisions 0459-0462) | 8.65 ms | 47.4 ms | 253 pages drawn, 2544 draws, update 1.27 ms |
| m312c (static layers) | 8.49-9.30 | 38.5-40.6 | 253 pages made again, 671 draws (all dynamic), update 0.44 ms; the fire's light left to the atlas (6 maps, not 12) |
| m312d, dynamic regions of 16 / 4 / 2 / 1 pages | 8.49-9.49 | 38.5-42.1 / 38.7-41.1 / 39.1-41.4 / 40.1-40.3 | — |
| m312d, the passes | opaque 3.15 ms, shadows 1.13 | opaque **31.96 ms**, shadows 1.90 | |
| m312e, the chandelier a point (the hard lookup alone) | opaque 2.71 | opaque **23.17** | |
| m312f, experiment 23 (the lookup compiled, never run) | — | 35.6 | |
| m312f, experiment 24 (its loops rolled); a point | — | 42.3-42.9; 31.9-32.9 | |
| m312g, the colour passes' requests left out | — | **12.67** (opaque 5.72); a point 9.52-9.72 (opaque 3.01) | |
| m312h (this decision; runs 2-4) | **8.65-9.53**; a point 7.82-8.76 | **11.14-12.37**; a point **8.77-9.51** | 246 pages made again, 666 draws in 25 passes, update 0.42 ms; the render thread 4.51 ms against 3.83 |

The lab at 1080p (m312h; medians of three, m312b's before the gather in brackets): a hard spot light 0.269 ms through
the atlas, 0.419 through its map (0.456); sized 0.364 → 1.60 (2.21); an omni light 0.327 → 0.469 (0.535), sized
0.484 → 1.65 (2.44); sized with the ball circling 0.589 → 1.91. The lab's views have little overdraw: the atomics cost
it little.

The osteria's frames inside (m312h, by night, the atlas and the maps side by side): the same room; the hams' and the
beams' soft shadows on the walls and the hood a little softer and less blotchy through the maps.

## Decision

KEEP. The osteria through the local maps 47.4 → 11.1-12.4 ms (the atlas 8.7-9.5); with the chandelier a point 8.8-9.5
against 7.8-8.8. The static layers took the dynamic casters' passes from 2544 draws to 666 a frame, the moving light's
maps and two thirds of the render thread's update out; most of the cost was the colour passes' atomics, not the maps.
Rejected: smaller dynamic regions (the time the same at 16, 4, 2 and 1 pages a side: the casters' fragments were never
the cost; the setting stays, 16), loops kept rolled (no faster).

Open: a sized light's lookup still costs the osteria's opaque pass 2.2 ms more than the atlas's PCSS (5.7 against
3.5 ms with the passes timed): 16 search taps and 16 filter taps a pixel; the maps' shadow passes 0.6 ms more than the
atlas's; the render thread 0.7 ms more.

# 0428 — The strand rasterizer timed on the RTX; its points lit once; its segments rasterized a tile at a time

Status: **KEEP** (the points pass; `rendering/fellow/strands/tiled`, on) · **REJECT** (each pixel's light from its
nearest strand alone) · the ribbons and the grass meshes stay the defaults · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/effects/fellow_strands.{h,cpp}`, `shaders/effects/fellow_strands.glsl`,
`servers/rendering/fellow_settings.cpp` · Check: `bench/strands_bench.gd` on the RTX 5070 Ti laptop at 1920 × 1080
(`--passes=1` for the passes' timestamps, `--tiled=0`), `bench/hair_check.gd --render_mode=strands [--tiled=0]` and
the regression suite on lavapipe

## Problem

Decisions 0418-0423 left the strand rasterizer's GPU time unknown (they ran on lavapipe alone): the reason FellowHair3D's
ribbons and FellowTerrainFoliage's meshes stayed the defaults. With the GPU back, `strands_bench.gd` (four heads of
10 000 strands seen close, 1.2 m, and as a group, 4 m; a meadow's grass within 20 m) measured it, alternating with what
it replaces in one process (GPU time of the frame, medians of three rounds, milliseconds):

| | ribbons / meshes | strands / blades |
|---|---:|---:|
| hair close | 2.01-2.06 | 5.83-6.24 |
| hair as a group | 1.88-1.94 | 2.59-2.65 |
| the meadow | 0.83-0.87 | 2.12-2.19 |

Two and a half to three times the ribbons' frame close up. The passes' own timestamps (new: `FellowEngine Strands
Points`, `Depth`, `Accumulate`, `Bin`, `Tiles`, `Composite`, `Depth Write` with `profiling/pass_timestamps`) put it in
the accumulation: close up 4.06 ms of 5.4 (the nearest depth 1.18, the clear 0.18); the ribbons' own passes there,
the depth pre-pass and the opaque pass, 1.33 ms.

## Change

* **The points pass** (`MODE_POINTS`). Each strand point is placed, lit (every light and shadow, the ambient light,
  the fog) and its motion found once, into a buffer of the frame's points (32 bytes each: its place on the screen, its
  light and motion in half floats, its fade and width); the segments read their two points. Before, each segment
  placed both ends and lit both (every point twice) and evaluated the guides four times. The points cost 0.16 ms close
  up — and the accumulation stayed 4.3 ms: the lighting was not what cost. The depth pass 1.18 → 0.86 ms.
* **Each pixel's light from its nearest strand** (tried, behind a setting): the accumulation down to the optical depth
  and the nearest strand's index (two words a pixel instead of seven atomic sums), its light read when composited.
  On lavapipe (`hair_check.gd`) the hair blotchy and grainy where the nearest strand changes from pixel to pixel (the
  front strands' weighted average is what smooths it). Rejected, taken out.
* **Tiles** (`rendering/fellow/strands/tiled`, on). The accumulation's cost is its global atomic sums — seven a
  covered pixel, thousands of strands over the same pixels. The segments are now binned into the strands' rectangle's
  16 × 16 pixel tiles (each tile they cross within their width's reach: a count, the counts' prefix sums, the entries),
  and a workgroup a tile rasterizes its segments twice — the nearest depth, then the coverage and the light — into
  shared memory (the tile's eight words a pixel, its pixels' scene depth), then writes the tile out once; the
  compositing and the depth write are unchanged. The per-pixel arithmetic is the same function as before, the sums the
  same integers: **the same picture bit for bit** (lavapipe, `hair_check.gd`'s five views, tiled against untiled).

## Measurements (RTX 5070 Ti laptop, 1080p; frame GPU time, three rounds)

| | ribbons / meshes | strands, untiled | strands, tiled |
|---|---:|---:|---:|
| hair close | 1.97-2.05 | 4.81-6.30 | 2.66-2.84 |
| hair as a group | 1.79-1.92 | 2.57-2.79 | 2.42-2.58 |
| the meadow | 0.79-0.88 | 2.24-2.33 | 1.87-2.01 |

The strand passes close up: points 0.17, bins 0.49-0.61, tiles 1.31-1.34, composite 0.06 ms — 2.0 ms against 5.2
untiled. As a group the tiles do not gain (0.97 ms: the 40 000 strands fall in few tiles, each tile's list long and its
shared sums contended; the bins' counters too, 0.45 ms). The grass: tiles 0.55, bins 0.1 ms.

`hair_light_check.gd` on the RTX: the hair's light against the matte card as on lavapipe (front 1.122, side 2.411).

## Also seen (the people on the RTX)

`person_look.gd` at 1080p (milestone 287's build, the strands drawn by the rasterizer): at the cast's distance (6 m) the
strands and the cards look the same; close up as on lavapipe (decision 0426, 0427). Giulia's yellow gown shows dark
streaks at her side in both pictures (not looked into).

## Decision

KEEP the points pass and the tiles (the same picture, half the time close up). The strands still cost more than what
they replace — close up 1.35 times the ribbons' frame (2.7 against 2.0 ms for four heads), as a group 1.3 times, the
blades 2.3 times the meshes — so the ribbons and the meshes stay the defaults; the strands are an option where they
are worth it (hair seen close). Next for their cost: the bins' contended counters (a workgroup's segments counted in
shared memory first), the dense tiles' lists split across workgroups.

# 0429 — The strand rasterizer's dense tiles shared among workgroups

Status: **KEEP** (`rendering/fellow/strands/tile_chunk`, 2048) · **REJECT** (the bins' runs) · Branch `fellow/geometry`
· Code: `servers/rendering/renderer_rd/effects/fellow_strands.{h,cpp}`, `shaders/effects/fellow_strands.glsl`,
`servers/rendering/fellow_settings.cpp`, `bench/strands_bench.gd` (`--tile_chunk`) · Check: `bench/strands_bench.gd`
on the RTX 5070 Ti laptop at 1080p (`--passes=1`); `bench/hair_check.gd --render_mode=strands` and the regression
suite on lavapipe

## Problem

Decision 0428's tiles halved the strands' cost close up, but not seen as a group: four heads of 10 000 strands at 4 m
fall in a few dozen tiles of thousands of segments each, a workgroup each — the GPU mostly idle while those few ran
(the tiles' pass 0.97 ms).

## Change

A tile with more than `tile_chunk` entries is no longer rasterized by one workgroup: the bins' scan counts each such
tile's chunks of `tile_chunk` entries and writes an indirect dispatch's size; `MODE_TILE` leaves the dense tiles'
pixels cleared; then a workgroup a chunk finds its nearest depths in shared memory and merges them into the
accumulation (`atomicMin`), and a second dispatch a workgroup a chunk adds its coverage, light and motion sums (the
nearest depth now all the chunks') with `atomicAdd`. The sums are the same integers: the same picture bit for bit
(lavapipe, `hair_check.gd`'s five views; with chunks of 64 entries, every tile dense, too).

`tile_chunk` (RTX, frame GPU time and the tile passes, ms):

| chunk | close: frame / tiles + dense | group: frame / tiles + dense |
|---:|---:|---:|
| (none: decision 0428) | 2.66-2.84 / 1.31 | 2.42-2.58 / 0.97 |
| 512 | 2.85 / 1.41 | 2.15 / 0.40 |
| 1024 | 3.05 / 1.40 | 2.15 / 0.43 |
| 2048 | 2.80 / 1.34 | 2.14 / 0.45 |
| 4096 | 2.84 / 1.51 | 2.27 / 0.60 |
| 8192 | 3.05 / 1.76 | 2.31 / 0.76 |

2048: the group 2.5 → 2.14 ms (the ribbons' 1.88), close up as before (2.8; the ribbons' 2.0), the meadow 1.98.

**Tried: the bins' runs.** The bins (counting and entering each segment in the tiles it crosses: 0.5 ms close up and
as a group) took four consecutive segments of a strand an invocation, a run of them in one tile alone entered with one
atomic — for the tiles' counters' contention. Slower (the count 0.25, the entering 0.37-0.45 ms; the frame close up
2.98-3.24): the counters were not the cost, and a quarter of the invocations ran four segments in series. Rejected.

The passes' timestamps now split the bins: `FellowEngine Strands Bin` (clear and count), `Bin Scan`, `Bin Scatter`,
and `Dense Tiles`.

## Decision

KEEP the dense tiles' chunks at 2048 entries. The strands now cost 1.14 times the ribbons' frame as a group and 1.4
times close up (where the tiles' own work, every segment rasterized twice, is the cost); the ribbons stay the default.

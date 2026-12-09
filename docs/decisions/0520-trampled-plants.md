# 0520 — Trampled plants

Status: **KEEP** (a property; nothing changes while it is 0, its default) · Branch `fellow/geometry` · Code:
`modules/fellow_fluid/fellow_foliage_pusher_3d.{h,cpp}` (`trample`, `trample_time`, the stamps, `_rt_trample()`),
`modules/fellow_fluid/fellow_foliage_trample.glsl` (new), `servers/rendering/renderer_rd/effects/fellow_weather.{h,cpp}`
(`set_trample()`, the block's `trample`), `render_forward_clustered.cpp` (binding 66), `effects/fellow_strands.cpp`
(binding 23), `scene_forward_clustered{,_inc}.glsl` (`fellow_trample_top()`), `effects/fellow_strands.glsl`
(`grass_trample_top()`) · Check: `benchmarks/tools/lavapipe/foliage_push.gd --trample=1`, the regression suite

## Problem

Decision 0515's plants give way to a pusher and stand up again behind it within its `trail` (half a second): a ball
rolled through a meadow left nothing behind. Grass walked or driven over stays down for a while — a path through a
meadow is how a game shows where someone went.

## Change

`FellowFoliagePusher3D.trample` (0..1, default 0) and `trample_time` (20 s):

* **Stamps.** Each frame, every pusher with `trample` that has moved 10 cm since its last stamp gives one: a capsule
  from there to where it is, its radius, its strength (not in the editor: there the plants are only pushed). They go to
  the renderer with the pushers.
* **The texture** (rgba32f, 256 × 256 cells of 25 cm: 64 m, anchored to the world and wrapping; 1 MiB): a cell holds
  the direction its plants lie times how far, a key telling which of the world cells that share it is meant (the cell's
  coordinates over 256, packed), and when it was trampled (the renderer's clock, modulo 4096 s). A compute kernel over
  the stamps' bounds keeps the stronger of what a cell has left and a stamp: the plants laid the way the pusher went and
  out from its path towards its edges. The kernel and the texture are made when a trampling pusher enters the tree.
* **The plants.** While some still lie down (until the last stamp's recovery is over) the weather's block carries the
  clock and the recovery and the texture is bound (66; the strands' 23); `fellow_wind_offset()` and the blades add, at
  the plant's root, the cell's direction × its strength × (1 − smoothstep(0, recovery, age)) × 0.7 of the height, with
  the push and the wind within decision 0515's reach. Without trampling: none of it (the texture black, the block's
  flag 0).

The kit: `P.Character.trample` 0.6 and `P.ball()` 0.8 (enemies none: a crowd would flatten everything).

## Measurements

lavapipe, `foliage_push.gd` (a ball rolling 3.6 m in 2.4 s, then standing; trample 1, `trample_time` 6 s; the meadow's
clumps seen from above against the same run without trampling):

| time | where the plants lie (the pixels changed) |
|---|---|
| 2.0 s (rolling) | from −3.54 m (where it started) to 0.44 m |
| 3.5 s (1.1 s after it stopped) | the whole path: −3.52 to 0.82 m |
| 6.0 s | −2.78 to 0.99 m: the path's first stamps (older than 6 s) stood up |
| 10.0 s | none: the picture identical to the run without |

29 stamps in all (one every 10 cm). The terrain's blades seen from the side: a swath laid towards the ball behind it.
The frame's CPU time on lavapipe with trampled grass in view: 403 → 425 ms (meadow), 457 → 472 ms (blades), the
stamping and the texture's reads together.

A soak (`--motion=circle`, milestone 364): eight balls trampling circles through the meadow for three minutes of game
time at 30 fps — 14 472 stamps, 5 429 hand-overs; no error; objects (1 609), resources and video memory flat; the
process's memory +0.25 MiB, the check's own list of frame times growing a value a frame.

Nothing changes without trampling: the meadow and the blades in a wind without pushers byte for byte milestone 357's;
the regression suite's `meadow`, `hair_strands`, `terrain`, `materials`, `instances`, `lights` identical.

## Decision

KEEP.

## Not done

* The cost on the RTX (a texel fetch a plant vertex while any lie down).
* Trampling per pusher's recovery: the longest of the trampling pushers' `trample_time` counts for all cells.
* The editor: plants are only pushed there (a trampled path would need the editor drawn until they stand up).

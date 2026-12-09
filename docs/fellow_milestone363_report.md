# FellowEngine — milestone 363 report (trampled plants)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0520 (a property, off by default). The cloud
container; no GPU.

## What

Decision 0515's plants part round a pusher and stand up behind it within half a second: nothing was left of a ball
rolled through a meadow. With `FellowFoliagePusher3D.trample` the plants it goes over lie down the way it went and
stand up again over `trample_time` (20 s): a path through the grass that lasts.

The pushers that trample give a stamp every 10 cm they move; a compute kernel presses the stamps into a texture
anchored to the world (64 m in 25 cm cells, wrapping, 1 MiB) — the direction the plants lie, how far, which world cell,
when. While some still lie down the wind's plants and the terrain's blades read it at their roots. Not in the editor.
The kit's player tramples (0.6), and its balls (0.8).

## Measured (lavapipe)

A ball rolling 3.6 m through the meadow, then standing; trample 1, recovery 6 s; from above, against the same run
without:

| time | the plants lying down |
|---|---|
| 2.0 s, rolling | from where it started (−3.54 m) to just ahead of it |
| 3.5 s, 1.1 s after it stopped | the whole path (−3.52 to 0.82 m) |
| 6.0 s | the oldest stretch stood up (from −2.78 m) |
| 10.0 s | none: the picture identical to the run without |

From the side the terrain's blades lie in a swath behind the ball. With trampled grass in view the frame's CPU time on
lavapipe rose 403 → 425 ms (meadow), 457 → 472 ms (blades). Without trampling nothing changes (byte for byte, wind and
blades; six regression scenes identical).

## Checks

* The regression suite's `meadow`, `hair_strands`, `terrain`, `materials`, `instances`, `lights`: identical.
* The class reference (`xmllint`, `make_rst.py --dry-run`), `clang-format`; the toolkit's selftest 64 of 64 (the kit's
  player and balls trampling).

## Next

The RTX: the pushers' and trampling's cost (Wind Lab), the first start on a fresh driver.

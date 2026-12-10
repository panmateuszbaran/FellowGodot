# 0544 — the kit's weather and fire as play

Status: **KEEP** (tools) · Branch `fellow/geometry` · Code: `tools/fellow_agent/proto_beacons/` (a new example),
`tools/fellow_agent/proto/proto.gd` (`P.fire()` on Compatibility), `tools/fellow_agent/selftest.py` · Check: the
example's play steps on Forward+, Mobile, Compatibility and headless; the selftest

## Problem

The prototyping kit has given FellowEngine's weather (`P.weather()`, milestone 374) and fire (`P.fire()`, decision
0534) one line each. No example used either: each of the five examples showed other parts of the kit. An agent starting
a game had nothing to copy for weather that changes during play, or for fires that the player lights.

On the Compatibility renderer `P.fire()` gave nothing to see. The gas is neither simulated nor drawn there, so a game
that lights a fire as feedback showed the player nothing.

## Change

* **`proto_beacons/`** (148 lines): five beacons, stone cairns with wood on them, on the hilltops of a dusk landscape of
  grass that parts round the player.
  * Walk to a beacon and press F (the new action `light`) to light it with `P.fire()`; the HUD hints when one is in
    reach.
  * A drizzle (`P.weather(self, "drizzle")`) builds into a storm over 150 s: the rain, its wetness and puddles, and the
    wind are raised with the storm's strength, and lightning (FellowLightning3D) is added at 70 % of it.
  * All five lit wins; the storm breaking first loses. The kit's title, end and pause screens and restart come with it.
* **Its `play` steps** check:
  * the title in a drizzle;
  * F from afar lights nothing, and beside a beacon it lights it (a FellowGasVolume3D on its wood);
  * the storm at 80 % (rain above 0.8, wind above 9 m/s, lightning);
  * the other four lit and the round won;
  * a restart puts the fires out and brings the drizzle back;
  * the storm breaking loses the round.
* **`P.fire()` on Compatibility** adds an additive glow over the emitter and an orange light under the volume, standing
  in for the flames. The smoke preset, which gives no light, gets neither. The node's warning still says that the gas
  is not drawn.
* The selftest plays the example headless, and the kit's docs name it.

## Measurements

The cloud container (lavapipe, llvmpipe), 640 × 360.

| renderer | the play steps | time | what the shots show |
|---|---|---|---|
| Forward+ | pass | 83 s | rain streaks at dusk, the lit beacon's flames lighting the cairn and the grass |
| Mobile (full precision) | pass | | the same, the flames drawn by the raster composite (milestone 375) |
| Compatibility | pass, with the gas node's warning | | rain, no flames; after the change a glow and a light on the lit beacon |
| headless | pass | | (the selftest's run) |

* Mobile's and Compatibility's steps took 72 s together.
* The selftest passes, 67 of 67 (two new checks).

## Decision

KEEP.

# FellowEngine — milestone 362 report (the kit's cars drive themselves)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0519 (tools). The cloud container; no GPU.

## What

The kit's car (milestone 360) raced alone. Now a car with a `route` (a `P.path()`'s frames) knows how far round it has
gone (`progress()`, `laps`), and with `autopilot` it drives itself along it — the driver milestone 360's test wrote,
now the kit's: aim at the road 12 m on (`lane` metres right of the middle), throttle up to what the bend ahead allows
(`grip` m/s² across, `top_speed`), brake when over it. The racing example has three rivals on the grid ahead of the
player, the player's place in the HUD and at the finish.

## Measured (headless)

| | |
|---|---|
| the rivals alone, a lap each from the grid | 32.5, 30.2, 30.3 s; none put back |
| a three-lap race of the rivals | 93.7, 85.7, 85.8 s; two put back (bumping each other in the bends) |
| the racing example's `play` steps | 29, all passing; "Finished 1st!" |

## Next

Overtaking (a lane change behind a slower car); the trampled meadow.

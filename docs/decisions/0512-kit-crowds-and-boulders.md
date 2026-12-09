# 0512 — The kit's crowds and boulders

Status: **KEEP** (tools) · Branch `fellow/geometry` · `tools/fellow_agent/proto/` (`proto.gd`'s `ball()`, `enemy.gd`'s
`weight`, `character.gd`'s `hit()` leaving a knock alone), `tools/fellow_agent/proto_square/` (new) · Check:
`selftest.py` on lavapipe, the square's `play` steps headless and drawn

## Problem

Decisions 0509 and 0510 (milestones 352-353) let a rigid body knock a `CharacterBody3D` and a character shove another,
measured on courses of capsules. The prototyping kit — what an agent writes a game from — used neither: its enemies
had no mass to be pushed (walls to the player and to a rolling ball), it had no ball to roll, and `P.Character.hit()`
set the velocity outright, so a game counting a boulder's hit as a lost heart would have thrown away the knock the
boulder had given.

## Change

* `P.ball(parent, center, radius, mass, material, rough)`: a rigid ball — a boulder (flat-shaded, few sides) or a ball.
* `P.Enemy.weight` (70 kg): its `rigid_pushed_mass` where the engine has it. A boulder knocks an enemy and the kit's
  character (450 N) shoves it; with `sight = 0` and no target an enemy is a passer-by wandering round its home: a crowd.
* `P.Character.hit(from, 0, 0)`: the hit counted (blinking, safe for a while) with the velocity left as it is.
* `proto_square/` (151 lines): a market square with stalls, eighteen passers-by, eight coins, three hearts; boulders
  sent down a ramp every 3.5 s (a pool of three, 300 kg, 0.75 m) roll across the square, knocking whoever they meet; one
  that catches the player faster than 2 m/s costs a heart.

## Measurements

The square's `play` steps (31), headless on the editor build, every one passing: a boulder from the ramp in the square
at more than 2 m/s within 3 s; a passer-by standing in the way shoved more than 0.5 m by the player walking into it; a
boulder rolled at 6 m/s at a passer-by carrying it 1.27 m and slowed to 1.26 m/s; one rolled at the player knocking it
back (more than 0.4 m) and taking a heart; all the coins, the win, a restart, the last heart to a boulder ("Flattened").
Drawn at 640 × 360 with draft pictures, the six screenshots looked at (the houses lowered to 3.5 m after the first
run: their shadows had covered half the square).

The agent toolkit's selftest: 62 of 62 (the arena's guards now shoved by the player as well; its steps unchanged).

## Decision

KEEP.

## Not done

* A boulder's hit measured by contact (the body's collisions): the game checks the distance and the boulder's speed
  each frame, as the kit's other touches do.
* People who step aside before they touch (avoidance): `NavigationAgent3D`'s, not the kit's yet.

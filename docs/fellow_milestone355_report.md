# FellowEngine — milestone 355 report (the kit's crowds and boulders)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0512 (tools). lavapipe in the cloud container; no
GPU.

## What

Milestones 352-353 made rigid bodies knock characters (decision 0509) and characters shove characters (0510); milestone
354 left "the kit's arena with a boulder and a crowd" for next. The prototyping kit now has them:

* `P.ball()` — a rigid ball: a flat-shaded boulder or a smooth ball.
* `P.Enemy.weight` (70 kg) — its `rigid_pushed_mass`: a boulder knocks it, the kit's character shoves it. An enemy with
  `sight = 0` and no target is a passer-by: a crowd is a few lines.
* `P.Character.hit(from, 0, 0)` — a hit counted (blinking, safe a while) with the velocity left alone: the boulder's
  knock is the knock.
* `proto_square/`, the kit's fourth example (151 lines): a market square with stalls, eighteen passers-by, eight coins
  and three hearts; every 3.5 s a 300 kg boulder rolls down a ramp across the square and knocks whoever it meets.

## Measured

The square's 31 `play` steps, headless and drawn (640 × 360, draft): a boulder from the ramp in the square faster than
2 m/s within 3 s; a passer-by shoved by the player walking into it; a boulder at 6 m/s carrying a passer-by 1.27 m and
slowed to 1.26 m/s; the player knocked back and a heart lost; all the coins and the win; a restart; the last heart to a
boulder. The six screenshots looked at; the houses lowered to 3.5 m after the first run (their shadows had covered half
the square).

## Checks

* The agent toolkit's selftest: 62 of 62 (the new example checked and played; the arena's guards are shoved by the
  player now, its steps pass as before).

## Next

1. The showcase's cold first frame (42 s with the skip on the RTX): the pipelines of every pass made for each new
   surface at its first frame.
2. People who step aside before they touch: avoidance for the kit's crowds.

# FellowEngine — milestone 353 report (characters push characters)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0510 (through the two properties of decisions 0312
and 0509; 0 by default). CPU in the cloud container; no GPU needed.

## What

After milestone 352 a rigid body coming at a character moved it, but two `CharacterBody3D`s were still walls to each
other: a character walking into another stopped with their capsules touching, and a crowd could only be walked round.

Now a character with a `rigid_push_force` pushes another that has a `rigid_pushed_mass` as it pushes a crate: the
other's velocity along the push brought up to the speed asked for, at most the force over its mass, added at the
other's own next `move_and_slide()` — whichever script runs first in the tick, and after whatever the other's script
did to its velocity. A character pushed on pushes the next with that too, so a crowd is pushed through one by the
next.

Measuring it found a gap in milestone 170's push itself: the slide zeroes the pusher's velocity against what it hits,
a crate as a wall, so a script that eases its velocity (the kit's character, most games') pushed from the little it won
back each tick — a 20 kg crate at a quarter to a third of walking pace. A pusher now keeps the pace of what it pushes.

## Measured

The crowd course (new, `benchmarks/tools/character_course/crowd_course.gd`; `run_course.py --course crowd`): a walker
asking for 4.6 m/s and easing towards it, everyone 70 kg and braking towards standing still at 14/s; 4 s, both
engines (GodotPhysics3D, Jolt):

| lane | stock | 500 N | 1500 N |
|---|---|---|---|
| one in the way | stopped at 1.90 m | the other pushed 1.73, 1.78 m (0.5 m/s) | 5.23, 5.35 m (1.5 m/s) |
| a crowd of sixteen (rows at 2.5-4.75 m), 15 cm between shoulders | stopped at 2.08 m | at 5.30, 5.92 m, its last row pushed ahead | through it, 6.5 m at 2.60, 2.58 s |
| one setting its velocity to zero each tick | stopped | 0.42 m | 1.27 m |
| two coming at each other; one with no mass | stopped | the same | the same |
| a 20 kg crate, the walker easing | 5.30, 3.46 m | 15.27, 15.50 m | |

The capsules never overlapped (closest 0.600-0.605 m between axes). The walker's `move_and_slide()`: alone as before;
while pushing 43-47 µs against 20-26 stopped (both bodies now moving).

## Checks

* Decision 0312's push course and decision 0509's pushed course identical to milestone 352's build on both engines
  (their bodies set their velocity outright, so the kept pace changes nothing there).
* The agent toolkit's selftest: 60 of 60 (the arena's crates pushed, its guard's chase and hit as before).
* The class reference (`xmllint`, `make_rst.py --dry-run`); `clang-format`.
* The image regression suite with the editor build: 71 of 71 as their goldens (no rendering code changed).

## Rejected

Pushed characters not passing the push on (the walker stopped in the crowd at 3.91, 4.18 m); the pusher's velocity
left as the slide made it (at 1500 N 0.82 m/s instead of 1.5); changing the other's velocity at once (which script ran
first would decide whether it lasted); a property of its own. Decision 0510 has the figures.

## Next

1. The kit's arena: a boulder rolling at the player and a market crowd to push through (decisions 0509, 0510 in a
   game).
2. The RTX: decisions 0501 and 0507 measured where they are meant for.

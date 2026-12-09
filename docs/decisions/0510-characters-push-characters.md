# 0510 — Characters push characters

Status: **KEEP** (no new property: a character is pushed when it has a `rigid_pushed_mass`, 0 by default) · Branch
`fellow/geometry` · Code: `scene/3d/physics/character_body_3d.{h,cpp}` (`_fellow_push_rigid_bodies()`,
`move_and_slide()`) · Check: `benchmarks/tools/character_course/crowd_course.gd` (new), `run_course.py --course
crowd`, both physics engines

## Problem

Decision 0312 let a character push crates and 0509 let rigid bodies push a character, but two `CharacterBody3D`s were
still walls to each other: both kinematic, neither moves the other. A character walking into another stopped 0.6 m
from it (their capsules touching) and stayed there; a crowd could not be pushed through, only walked round — and a
game's crowd is where that is asked for most.

Measuring it showed a second gap, in 0312's own push: `move_and_slide()` slides the velocity along what stopped the
body, a crate as a wall, so a script that eases its velocity towards the speed wanted (as the prototyping kit's
character does, and most do) pushed next tick from what it had won back in one tick, not from its walking speed. 0312's
course set its body's velocity outright every tick and never saw it: there a 20 kg crate went at walking pace; pushed
by a walker easing at 14/s it went 3.5-5.3 m in 4 s, a quarter to a third of that.

## Change

0312's push, after the move, takes another `CharacterBody3D` it was stopped by as it takes a rigid body, when that
character has a `rigid_pushed_mass` (0, the default: a wall, as stock):

* The same contacts (steeper than floor), the same direction (along the ground) and the same velocity asked for.
* The other's velocity along the push — its `velocity` and what it was given and has not moved by yet — brought up to
  the velocity asked for: the impulse `(wanted − has) · m`, at most `rigid_push_force` for the tick, over its mass.
* Given as velocity that the other adds at the start of its own next `move_and_slide()`, whenever that runs in the
  tick: whichever of the two scripts runs first, and after whatever the other's script did to its `velocity`. A
  character that does not call `move_and_slide()` is not moved.
* What a character was pushed with this tick — by a rigid body (0509) or by characters — goes into the velocity it
  pushes with: a character pushed on pushes the next (a crowd is pushed through one by the next), a character knocked
  by a boulder into a crate pushes the crate.

And for what it pushes, a crate as a character: **what is pushed away is not a wall**. After the push the body's
velocity along it is raised back to the speed the pushed goes on at (at most the speed it asked for): the slide had
taken it to zero. A heavy crate held by its friction leaves it near zero, a light one at its pace.

How far a pushed character goes is its script's: one that eases its velocity towards standing still brakes against
the push, one that sets it to zero every tick has one tick's push at a time.

## Measurements

The crowd course (new): capsules 0.3 m × 1.8 m, every body 70 kg, a walker asking for 4.6 m/s (the kit's character)
and easing its velocity towards it at 14/s, the others easing towards standing still at 14/s; 4 s, 60 Hz, headless,
editor build on the cloud CPU. GodotPhysics3D, Jolt; "stock" is the last milestone's behaviour (no mass to be pushed):

| lane | stock | 70 kg, 500 N | 70 kg, 1500 N |
|---|---|---|---|
| one standing in the way, 2.5 m ahead | walker stopped at 1.90 m, the other unmoved | walker 3.61, 3.67 m; the other pushed 1.73, 1.78 m | past 4 m at 1.95, 1.92 s; pushed 5.23, 5.35 m |
| a line of five, 5 cm between shoulders | stopped at 1.90 m | 3.63, 3.67 m (the middle one pushed ahead) | past 4 m at 2.03, 1.92 s |
| a crowd of sixteen (rows at 2.5-4.75 m), 15 cm between shoulders | stopped at 2.08 m | at 5.30, 5.92 m, its last row pushed ahead; none moved more than 0.41 m | through it: 6.5 m at 2.60, 2.58 s, out at 13.1 m; none moved more than 0.48 m |
| one that sets its velocity to zero every tick | stopped | pushed 0.42 m | 1.27 m |
| one coming at the walker | both stopped, nose to nose | the same | the same |
| one with no mass to be pushed (0) | stopped | the same | the same |
| a 20 kg crate (0312), the walker easing | pushed 5.30, 3.46 m | 15.27, 15.50 m (at walking pace) | |

* Pushing a character that brakes at 14/s settles where the force meets the brake: 500 N / (70 kg · 14/s) = 0.51 m/s,
  measured about 0.5 m/s from the meeting on (1.73-1.78 m in the 3.5 s after it); 1500 N: 1.53 m/s, measured about
  1.5 (5.23-5.35 m).
* The capsules never overlapped: the closest axes 0.600-0.605 m (0.6 m: touching; stock's head-on 0.597).
* Decision 0312's push course (stock, and 500 N with 80 kg standing) and decision 0509's pushed course (stock and
  80 kg) identical, lane for lane, to the last milestone's build on both engines (move times aside): their bodies set
  their velocity outright, so what the slide does to it changes nothing there.
* `move_and_slide()` of the walker, the median of five alternating 8 s runs, masses 0 against 70 kg (Jolt;
  GodotPhysics3D):

  | lane | 0 kg | 70 kg |
  |---|---|---|
  | alone | 20.3; 32.0 µs | 21.1; 31.9 µs (within the runs' spread) |
  | stopped by one with no mass | 16.9; 25.3 | 23.6; 27.8 (decision 0509's query finding it within reach) |
  | a line: stopped, against pushing | 20.5; 26.2 | 42.8; 46.9 (both bodies move and slide along each other) |
  | the crowd | 43.8; 75.4 | 49.9; 66.6 |
* The agent toolkit's selftest: 60 of 60 (the kit's character is pushable at its `weight` and eases its velocity, as
  the course's walker; the arena's crates pushed; the kit's guards have no push force and no mass, so they are walls
  as before).

## Decision

KEEP: characters with a mass to be pushed are pushed by characters with a push force, through the two properties a
character already had; with either at 0 a character is the wall it was. A pusher keeps the pace of what it pushes.

## Rejected / not done

* **Pushed characters not passing it on** (0312's velocity asked for alone): the pushed did not push the next and the
  walker stopped in the crowd at 3.91 (GodotPhysics3D) and 4.18 m (Jolt); passing it on, 4.28 and 4.36 m; with the
  pace kept as well, 5.30 and 5.92 m.
* **The velocity left as the slide made it**: at 1500 N the one in the way went 0.82 m/s instead of 1.5 (the walker
  pushing with the 23 % of its speed it won back each tick); the crate as in the stock column.
* **The other's `velocity` changed at once** (instead of at its next move): whether it lasted would depend on which
  script ran first that tick — a script that sets its velocity after would undo it. Not measured; the pending push is
  added after the other's script whichever ran first.
* **A property of its own** (a "character push force"): the force a character pushes with and the mass it is pushed
  as are the same whether the other is a crate or a person.
* **Avoidance** (`NavigationAgent3D`'s, steering round each other) is the other half of a crowd — people stepping
  aside before they touch; it is untouched and works with this.

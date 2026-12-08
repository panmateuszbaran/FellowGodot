# FellowEngine — milestone 352 report (characters pushed by what comes at them)

Status: **FINAL** (2026-12-08). Branch `fellow/geometry`. Decision 0509 (a property, 0 by default). CPU in the cloud
container; no GPU needed.

## What

Decision 0312 (milestone 170) let a character push crates and weigh on seesaws, and left being pushed undone: to the
physics step a `CharacterBody3D` is a kinematic wall, and what moved it when a ball or a boulder rolled into it was
`move_and_slide()`'s recovery, getting it out of the overlap at no speed of its own — shoved 1.5-2.8 m while its
velocity stayed 0, the objects rolling on as off a wall.

`CharacterBody3D.rigid_pushed_mass` (kg) changes that. Before each move, a query 0.2 m out finds the rigid bodies
that will meet the character in the tick, and each exchanges momentum with it as two bodies meeting without a bounce:
the character's `velocity` gains the push along the contact's normal, the rigid body loses as much, its mass and
inertia at the contacts' middle taken into account. Only the rigid body's own approach counts (a character walking
into a crate is 0312's push), and the floor stood on is left out (moving platforms carry the character as before).
The push is in `velocity`, so a game sees it, animates it and lets it fade — the prototyping kit's `P.Character`,
which eases its velocity, now sets its `weight` (70 kg) here too.

## Measured

The pushed course (new, `benchmarks/tools/character_course/pushed_course.gd`; `run_course.py --course pushed`):
capsules standing and bracing (8 m/s² on the floor), objects rolled, slid or swung at them; both engines, 80 kg against
stock:

| lane | stock (GodotPhysics3D, Jolt) | 80 kg (GodotPhysics3D, Jolt) |
|---|---|---|
| ball, 10 kg at 4.74 m/s | shoved 1.68, 2.81 m at 0 m/s; the ball on at 0.55, 0.89 m/s | 0.03, 0.05 m at **0.52 m/s** (ideal 0.53); the ball stopped |
| boulder, 400 kg at 3.65 m/s | 1.51, 2.61 m at 0 m/s | carried 3.93, 4.48 m at **3.03, 3.04 m/s** (ideal 3.04) |
| crate on ice, 60 kg at 3.75 m/s | 1.77, 2.38 m at 0 m/s | 0.29 m at 1.40, 1.43 m/s (the crate turned by the hit above its centre); stopped |
| log, 50 kg on a rope | 0.20, 0.25 m at 0 m/s | knocked 0.65, 0.48 m at 2.73, 2.23 m/s |
| walking into a resting crate | 5.97, 5.98 m | the same |
| standing on a slab sliding on ice | 3.32 m | the same |

`move_and_slide()`, median of five alternating runs: +0.8-1.4 µs standing alone, +5-8 µs with a rigid body within
reach every tick; with something coming at the character, faster than stock (no longer recovered out of it tick
after tick).

## Checks

* The two lanes that must not change, unchanged on both engines; at 0 kg the function is not called.
* The agent toolkit's selftest with the kit's character at 70 kg: 60 of 60 (the arena's crates pushed, the guard's
  chase and hit, the 2D example, the recording).
* The class reference: `xmllint` against `class.xsd`, `make_rst.py --dry-run` without warnings.
* The image regression suite with the editor build: 71 of 71 as their goldens (no rendering code changed).

## Rejected

The depth taken as reported (no impulse at all: both engines recover the test body out of the inflated shapes before
reporting it — traced); bodies only once touching (a crate on ice gave 1.83 m/s, above what an inelastic meeting
allows, the physics step's contact acting too); the impulse at one contact instead of their middle; a knock-back
velocity of its own apart from `velocity`. Decision 0509 has the figures.

## Next

1. The kit's arena: a boulder rolling down a ramp at the player (the new behaviour in a game, with a sound on the hit).
2. A character against a character (two `CharacterBody3D`s have no momentum for each other in either engine).
3. The RTX: decisions 0501 and 0507 measured where they are meant for.

# 0509 — Characters pushed by the rigid bodies that come at them

Status: **KEEP**, a property (0 by default: stock's behaviour) · Branch `fellow/geometry` · Property
`CharacterBody3D.rigid_pushed_mass` · Code: `scene/3d/physics/character_body_3d.{h,cpp}`
(`_fellow_pushed_by_rigid_bodies()`, called at the start of `move_and_slide()`) · Check:
`benchmarks/tools/character_course/pushed_course.gd` (new), `run_course.py --course pushed`, both physics engines

## Problem

Decision 0312 let a character push crates and weigh on seesaws, and left the other way round undone: a rigid body
coming at a `CharacterBody3D` does not move it. To the physics step the character is kinematic, a wall of infinite
mass; what moves it is `move_and_slide()`'s recovery, which only gets it out of what overlaps it, at no speed of its
own. A 10 kg ball rolled at 4.7 m/s at a standing character shoved it 1.7 m on GodotPhysics3D and 2.8 m on Jolt at
0 m/s and rolled on; a 60 kg crate sliding on ice shoved it 1.8 and 2.4 m; a 400 kg boulder 1.5 and 2.6 m, slowing to
0.5-0.9 m/s against a person as against a car. The momentum went nowhere: the character never had a velocity a game
could see, animate or let fade.

## Change

`rigid_pushed_mass`, the character's mass in kilograms, 0 by default (the call is skipped: stock's path). Above 0, at
the start of `move_and_slide()`:

* One `body_test_motion()` with no motion and a margin of what a body at 12 m/s covers in the tick (0.2 m at 60 Hz),
  the floor stood on in the last tick excluded (its contacts would fill the six collisions and lift the recovery),
  collisions from recovery reported.
* A rigid body (`BODY_MODE_RIGID`, `RIGID_LINEAR`) not under the feet counts when its velocity at the contact along the
  normal, less the character's own going away along it, is above 0.05 m/s, and it closes the gap within the tick. Both
  engines report the depth after recovering the body out of the inflated shapes, so the gap where the body is is the
  margin less the depth less the recovery along the normal (`result.travel`).
* Per rigid body: the normal of its fastest contact, the impulse at the middle of its contacts (a face met flat does
  not spin), `J = approach / (1 / m + 1 / m_rigid at the contacts)` — two bodies meeting without a bounce, the rigid
  body's mass and inertia at that point. `velocity += n · J / m`, the rigid body gets `−n · J` there.

Only the rigid body's own approach counts: a character walking into a crate is decision 0312's push, and walking into
an oncoming ball is not hit harder for it. The push is in `velocity`: a script that eases it towards the speed wanted
lets it fade; one that sets it from the input every frame overwrites it. The prototyping kit's `P.Character` sets its
`weight` (70 kg) here as on `rigid_standing_mass`; it eases its velocity, so a hit carries it.

## Measurements

The pushed course (new): capsules 0.3 m × 1.8 m standing still (velocity damped at 8 m/s² on the floor, as a person
braces), rigid bodies rolled, slid or swung at them, 4 s, push force 500 N (0312 on), 60 Hz, headless, editor build on
the cloud CPU. "Top" is the character's largest speed; the object's velocity is taken 1.6 m from the body and 0.75 s
later. Stock against 80 kg:

| lane | GodotPhysics3D stock | **80 kg** | Jolt stock | **80 kg** |
|---|---|---|---|---|
| ball, 10 kg at 4.74 m/s (ideal 0.53 m/s) | shoved 1.68 m at 0 m/s; ball 0.55 m/s | **0.03 m, 0.52 m/s; ball stopped** | 2.81 m at 0; 0.89 | **0.05 m, 0.52; stopped** |
| boulder, 400 kg at 3.65 m/s (ideal 3.04) | 1.51 m at 0; boulder 0.54 | **3.93 m, 3.03; boulder 2.39** | 2.61 m at 0; 0.93 | **4.48 m, 3.04; 2.46** |
| crate on ice, 60 kg at 3.75 m/s | 1.77 m at 0; crate 0.62 | **0.29 m, 1.40; stopped** | 2.38 m at 0; 0.83 | **0.29 m, 1.43; stopped** |
| log, 50 kg on a 3 m rope | 0.20 m at 0 | **0.65 m, 2.73** | 0.25 m at 0 | **0.48 m, 2.23** |
| walking into a resting 20 kg crate (0312) | 5.97 m, crate 1.44 | 5.97 m, 1.44 | 5.98 m, 1.50 | 5.98 m, 1.50 |
| standing on a 200 kg slab sliding on ice | 3.32 m | 3.32 m | 3.32 m | 3.32 m |
| standing alone | 0 | 0 | 0 | 0 |

* The ball and the boulder at the ideal common velocity (`m_rigid · v / (m_rigid + 80)`) within 2 %. The crate meets
  the capsule on its upper half (0.3-0.8 m, its centre at 0.4 m): the impulse there turns it too, and the character
  gets 1.40-1.43 m/s instead of 1.61 — the same figure computed by hand with the cube's inertia.
* The two lanes that must not change did not, to the centimetre, on both engines; at 0 kg the function is not called.
* `move_and_slide()`'s time, the median of five alternating runs of 8 s: standing alone 5.4 → 6.8 µs (Jolt), 9.5 →
  10.3 µs (GodotPhysics3D); walking into the crate, a rigid body within reach every tick, 27.5 → 35.2 and 30.1 →
  35.8 µs; on the slab 8.3 → 10.3 and 18.4 → 22.3 µs. With something coming, no slower: the body is no longer
  recovered out of a ball pressing into it tick after tick (the ball's lane 46 → 38 and 50 → 36 µs).
* The agent toolkit's selftest with the kit's character at 70 kg: 60 of 60 (the arena's crates pushed, a guard's
  chase and hit as before).

## Decision

KEEP: a property, 0 by default; the kit's character uses it.

## Rejected / not done

* **The depth taken as reported** (the gap the margin less the depth): no impulse at all on either engine, the
  course's figures identical to 0 kg. A trace showed the ball at 1.2 m/s, 0.17 m off by that reckoning: the engines
  had recovered the test body out of the 0.2 m-inflated shapes first (Jolt's `_body_motion_recover`, GodotPhysics3D's
  the same) and reported the depth at the recovered place.
* **Only bodies touching** (the margin twice the safe margin, no look ahead): nearly the same on these lanes (the ball
  0.52-0.53 m/s, the boulder 3.07-3.10), but the crate on ice gave the character 1.83 m/s on GodotPhysics3D, above
  the 1.61 an inelastic meeting allows: the physics step's contact with the kinematic body and the exchange both acted
  on it. Meeting it in the tick before keeps the exchange the only one.
* **The impulse at the fastest contact** (instead of the contacts' middle): the same on Jolt; on GodotPhysics3D the
  character got 1.50 m/s from the crate and 2.18 from the log (at the middle 1.40 and 2.73) — the point one of the
  manifold's, whichever the engine lists first, where the middle of a face met flat is where it presses.
* **A velocity of its own** (a knock-back added to the move and decayed apart from `velocity`): a script would neither
  see it nor be able to cancel it; `velocity` is what a game animates and what `get_real_velocity()` reports.
* **Swinging doors and hinged bodies** are rigid bodies and are covered (the log is on a pin joint); static and
  animatable bodies, and other characters, are not pushed against: they have no momentum to give.

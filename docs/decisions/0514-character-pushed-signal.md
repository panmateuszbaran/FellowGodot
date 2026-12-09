# 0514 — A character tells what pushed it

Status: **KEEP** (a signal; emitted only where decisions 0509-0510 push) · Branch `fellow/geometry` · Code:
`scene/3d/physics/character_body_3d.{h,cpp}` (`_fellow_pushed_by_rigid_bodies()`, `_fellow_push_rigid_bodies()`,
`move_and_slide()`) · Check: the pushed and crowd courses (`benchmarks/tools/character_course/`), the kit's square

## Problem

Since decisions 0509 and 0510 a rigid body coming at a `CharacterBody3D` and a character walking into another change
its `velocity` — but a game did not know it had happened, or what did it. The kit's square (decision 0512) counted a
boulder's hit by watching every boulder's distance to the player's chest and its speed each frame, and its record left
"a boulder's hit measured by contact" undone. A game wants that moment for a lost heart, a stagger animation, a sound.

## Change

`CharacterBody3D.pushed(by: Node3D, impulse: Vector3, position: Vector3)`:

* Decision 0509's push: for each rigid body that met the body in the tick, in `move_and_slide()` before the move —
  `by` the rigid body, `impulse` the momentum it gave (the normal times the exchange's impulse: the change of `velocity`
  times `rigid_pushed_mass`), `position` the middle of its contacts.
* Decision 0510's push: the pusher records itself, the momentum and the contact with the pending velocity; the pushed
  body emits one signal per pusher at the `move_and_slide()` that adds it.

Nothing else changes; with neither mass set nothing is emitted. The kit's square counts a heart from the signal — a
rigid body's push over 80 kg·m/s (a walk's momentum for the player's 70 kg), the knock being the boulder's own — and
keeps the distance check only where the engine has no such signal.

## Measurements

The courses with the same results as before, lane for lane, on both engines (80 kg; GodotPhysics3D, Jolt):

| lane | signals | momentum reported |
|---|---|---|
| a 10 kg ball at 4.74 m/s | 6, 15 | 53.6, 59.3 kg·m/s (the first exchange 41.6: 80 kg × 0.52 m/s; the rest the ball pressing on while the body brakes) |
| a 400 kg boulder at 3.66 m/s | 143, 162 | 1545, 1743 kg·m/s (it carries the body along) |
| a crate on ice; a log on a rope | 15, 17; 18, 25 | 216, 210; 283, 254 kg·m/s |
| walking into a crate; on a sliding slab; alone | 0 | — |

All from the object rolled at the body. The crowd course (Jolt, 70 kg, 500 N): one standing in the way 213 pushes,
1775 kg·m/s — 8.33 a tick, the push force for a tick (500 N / 60); two coming at each other 417 (each pushing the
other); one that cannot be pushed, a crate, alone: 0. The square's 34 `play` steps pass with its hearts from the
signal.

## Decision

KEEP.

## Not done

* A signal for the rigid bodies the body pushes (decision 0312): `get_slide_collision()` already reports them.

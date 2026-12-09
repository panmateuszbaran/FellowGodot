# FellowEngine — milestone 357 report (a character tells what pushed it)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0514 (a signal). The cloud container; no GPU.

## What

Decisions 0509 and 0510 let a rigid body knock a `CharacterBody3D` and a character shove another by changing its
`velocity` — silently: a game could not tell that it had happened or what did it. The kit's square counted a boulder's
hit by watching distances and speeds every frame.

`CharacterBody3D.pushed(by, impulse, position)` now says it: emitted where those decisions push the body — by a rigid
body in `move_and_slide()` before the move, by another character at the move that adds its push — with the pusher, the
momentum it gave (kg·m/s) and the contact. With neither mass set nothing is emitted and nothing else changes. The
kit's square takes a heart for a rigid body's push over 80 kg·m/s (a walk's momentum for the player's 70 kg).

## Measured

The pushed and crowd courses with the same results as milestone 353's, lane for lane, on both engines; the signals:

| lane | signals (GodotPhysics3D, Jolt) | momentum reported |
|---|---|---|
| a 10 kg ball at 4.74 m/s, 80 kg body | 6, 15 | 53.6, 59.3 kg·m/s — the first exchange 41.6 (80 kg × 0.52 m/s) |
| a 400 kg boulder at 3.66 m/s | 143, 162 | 1545, 1743 kg·m/s, carrying the body along |
| one character pushing another (Jolt, 500 N) | 213 | 1775 kg·m/s: 8.33 a tick, 500 N for a sixtieth of a second |
| walking into a crate, on a sliding slab, alone, a wall | 0 | — |

## Checks

* The square's 34 `play` steps with its hearts from the signal; the agent toolkit's selftest 62 of 62.
* The class reference: the signal's entry against `--doctool`'s, `xmllint`, `make_rst.py --dry-run`; `clang-format`.

## Next

1. The first start on a fresh driver — on the RTX.
2. A stagger from the signal in the kit's character (a hard knock seen as well as felt).

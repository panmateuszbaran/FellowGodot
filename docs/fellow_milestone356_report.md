# FellowEngine — milestone 356 report (the kit's crowds step aside)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0513 (tools). The cloud container; no GPU.

## What

Milestone 355 gave the prototyping kit a crowd — passers-by the player shoves and boulders knock (decisions 0509-0510).
People in a crowd step aside before they touch; the kit's walked into each other. Now `P.Enemy.avoidance` makes an
enemy an avoidance agent of its world's navigation map (NavigationServer3D's RVO on the ground plane: the velocity it
wants in, the one that keeps clear out, a tick later), and `P.Character.avoided` an agent the crowd yields to. Off by
default — a guard should not step aside from what it chases — and on in `proto_square/`.

## Measured

The square headless, boulders stopped, the passers-by sampled every 0.1 s for 15 s, two runs each:

| | touching pairs per sample | passers-by the player touched walking 18 m through the square |
|---|---|---|
| without avoidance | 0.10, 0.13 | 0, 1 |
| **with** | **0, 0** | **0, 0** |

## Checks

* The square's `play` steps: 34 (a new one: no two passers-by touch over 5 s), all passing headless.
* The agent toolkit's selftest: 62 of 62 (the arena's guards without avoidance, as before).

## Next

1. The first start on a fresh driver (milestone 354's next): the pipelines of passes a surface's first frame does not
   draw made later — on the RTX.
2. The areas not worked on since m293: vegetation near the camera, groomed hair, many shadowed lights' look.

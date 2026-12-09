# FellowEngine — milestone 361 report (the kit's people stagger)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0518 (tools). The cloud container; no GPU.

## What

A boulder carried the kit's player off standing upright like a post: the body moved (decisions 0509-0510), the looks
did not. Now each push the `pushed` signal (decision 0514) tells of tilts the character's and enemies' looks about the
feet the way it went — as a body toppling about its feet would take the push's speed — sprung back upright (1.5 Hz,
half damped, at most 35 degrees). `stagger` (1) its share; `lean.degrees()`, `lean.most`.

## Measured (headless, the square's `play` steps)

| | tilt |
|---|---|
| a passer-by shoved by the player (450 N) | up to 4.1° |
| the player knocked by a 300 kg boulder | up to 24.7°; 5.3° after 0.5 s, 1.2° after 1 s, upright after 1.5 s |

The square's 38 steps pass (a passer-by's avoidance off for the shove's step, so that it is shoved rather than
stepping aside).

## Checks

* The toolkit's selftest with milestones 360-361: 64 checks (see milestone 360's report).

## Next

Cars that drive themselves (opponents); the trampled meadow.

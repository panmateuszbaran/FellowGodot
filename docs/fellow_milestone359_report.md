# FellowEngine — milestone 359 report (a light function freed with its light)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0516 (a fix). The cloud container; no GPU.

## What

The editor check logged 18 errors, with milestone 357's build as well: a light function's texture (binding 65) no
longer valid, a uniform set not made, a draw without it. The check frees a sun together with its
`FellowLightFunction3D` and the light function's texture. The light storage kept the frame's light function texture
until the next frame's light update, and the passes drawn before that update — the sun's shadows — used the freed one.

The light storage's accessors now answer "no light function" while the kept texture is no longer valid; every user
already falls back to white then.

## Measured

| check | milestone 358's build | now |
|---|---|---|
| `benchmarks/tools/light_function/freed.gd` (lavapipe, Forward+): errors after the free | 4 | 0 |
| the editor check: errors in its log | 18 | 1 (the audio driver's, no sound device) |
| Mobile | 0 | 0 |

The regression suite's nine light scenes (`light_function`, `sun_function`, `sun_shafts`, `sun_gi`, `ies_fog`, `ies_gi`,
`ies_lights`, `lights`, `shadows`): identical to their goldens.

## Next

The racing prototype (milestone 360), the kit's stagger (361).

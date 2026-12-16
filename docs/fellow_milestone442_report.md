# FellowEngine — milestone 442 report (Compatibility's decals in Forward+'s order)

Status: **FINAL** (2026-12-16). Branch `fellow/geometry`. Decision 0600. The cloud container; no GPU.

## What

A gap measurement after milestone 441 showed Compatibility at 0.575 levels from Forward+ without GI. `decals` (0.73)
had the spot milestone 439 fixed on Mobile: where two decals overlap, the other one is drawn on top.

Both renderers sort a frame's decals nearest first:
* **Forward+** walks them from the highest index down, so the nearest is applied last, on top.
* **Compatibility** (decision 0560) applied a draw's decals nearest first, so the farthest ended on top.

**The change (decision 0600):** Compatibility still takes a draw's 8 nearest decals, and now applies them farthest
first. This is a fix under the existing option, `rendering/fellow/shading/compatibility_decals`.

## Measurements

Compatibility with every option, levels from Forward+:

| scene | before | **after** |
|---|---:|---:|
| `decals` | 0.73 | **0.36** |

* Of the 183 pictures in the suite's Compatibility groups, only the three of `decals` changed. They were re-blessed.
* Compatibility's mean without the GI scenes went from 0.575 to 0.569.
* What is left in `decals` is a thin line along each decal's edges, from how its textures are sampled there.

**The suite:** 318 of 319 scenes identical to their goldens (the three `decals` pictures of the Compatibility groups
re-blessed) and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged;
the release template's pictures identical to the editor build's; no errors; 108 minutes.

## Next

Compatibility's largest gaps outside GI:
* `screen_light` (2.02): the area light's colour, bluer on Forward+.
* `fire` (1.91): compute-only gas.
* `terrain_vt` (1.51): the compute-only virtual texture.
* `blades_wind` (1.41).
* `soft_lights` (1.25), `glossy_horizon` (1.20), `materials` (1.18), the terrains (1.0-1.1).

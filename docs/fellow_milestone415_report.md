# FellowEngine — milestone 415 report (Compatibility's spot shadow bias as Forward+'s)

Status: **FINAL** (2026-12-13). Branch `fellow/geometry`. Decision 0572. The cloud container; no GPU.

## What

Milestone 414 left a finding: on Compatibility, one metal column in FellowBench's Lights Lab was lit in horizontal
bands, on the RTX and on llvmpipe, where Forward+ draws it clean. Stock Compatibility draws them too.

**The cause.** A spot light 11 m away lights the column nearly head-on. With the light's `shadow_bias` raised from 0.03
to 0.2 the bands go, so the surface shadows itself for want of depth bias. The renderers apply that bias differently:
* **Forward+ and Mobile** draw the shadow map without a bias and add `shadow_bias / 100` to the receiver's depth in the
  map's space where they read it. In metres the offset grows with the distance from the light.
* **Compatibility** pushes the casters away from the light while drawing the map, by `shadow_bias × range / 10` over
  their distance. The offset shrinks with distance: 6 mm at 11 m with the defaults.

**The change.** `rendering/fellow/shadows/compatibility_spot_bias` (off, start-up) applies Forward+'s scheme on
Compatibility:
* the spot light's map is drawn without a bias;
* the scene shader adds `shadow_bias / 100` to the shadow coordinate's depth.

Omni lights already match: both renderers subtract the bias in metres from the distance they compare.

## Measurements

Compatibility with every option, lavapipe, against Forward+'s golden:

| scene | stock's bias | **Forward+'s** |
|---|---:|---:|
| `shadowed_street` (new: the Lab with its 22 shadowed lights only) | 1.317 | **0.810** |
| `spot_shadows` (thin casters, a ball) | 5.018 | **4.637** |
| `ies_lights` | 0.340 | 0.330 |
| `lights`, `soft_lights` | 1.857, 2.026 | the same |

* `shadowed_street`: pixels more than 16 levels from Forward+'s go from 578 to 4, the column's bands gone.
* `spot_shadows`: the rings on its ball gone. The fence's and the lattice's shadows stay attached to them.

**Cost:** not measured, no GPU. It is one add in the vertex stage of a spot light's pass.

**The suite:** 198 scenes (7 new: `shadowed_street` in `base` and `compatibility_all`, the group
`compatibility_spot_bias`), 196 identical to their goldens and `gi_cover` 1 level off in 0.08-0.1 % of its pixels in
`base` and `sdfgi_gather` (SDFGI's known variation, also between the template and the editor build in `sdfgi_gather`);
the release template's other pictures identical to the editor build's; no errors; 83 minutes.

## Next

* **Area lights** in the light grid and the volumetric fog.
* **The volumetric fog's lights from the grid**: it reads the light blocks' 32 of each kind.
* **Defaults (the owner's call):** whether the Compatibility options should be on by default.

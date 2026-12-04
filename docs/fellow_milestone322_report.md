# FellowEngine — milestone 322 report (a sun's light function in the fog)

Status: **FINAL** (2026-12-04). Branch `fellow/geometry`. Decision 0474. In the cloud (lavapipe); no GPU for now.

Milestone 321 gave a sun a light function: a canopy's dappled shade on the ground. In fog, light under a canopy comes
down in shafts through the gaps — the fog glowed evenly instead.

* **Decision 0474** (under `rendering/fellow/lights/projectors_in_fog`, on): the volumetric fog's light pass multiplies
  the sun's light function into its in-scattering — the scene's own function data, its texture repeated at a mip that
  matches the froxel's width.

## Checks

* Lavapipe (`benchmarks/tools/light_function/sun_fog.gd --uniform=1`): a uniform function of half the light, the fog
  0.5022 of the fog without it (0.503 expected), the worst pixel 1 % off; the lab's canopy: shafts through the gaps.
* The regression suite's new scene `sun_shafts` (the same picture in two runs).
* The image regression suite with the release template: 70 of 70 as their goldens.

## Not done

* The GI's sun light without the function; the Mobile renderer.
* The RTX: the fetch a froxel not timed.

## Next

1. On the RTX when it may be used: milestone 314's two decisions in the osteria, then 315-322's costs.
2. The local maps' shadow passes (0.6 ms more than the atlas's in the osteria).
3. Areas not worked on since m293: GI's thin geometry and small rooms, hair as strands by default, vegetation near the
   camera.

# FellowEngine — milestone 324 report (a sun's light function in the GI)

Status: **FINAL** (2026-12-05). Branch `fellow/geometry`. Decision 0476. In the cloud (lavapipe), while milestone 323's
job (the RTX's costs of milestones 314-322) waits for the laptop's job queue.

Milestones 321 and 322 gave a sun a light function on surfaces and in the fog. SDFGI's light still came from the bare
sun: under a canopy the bounce light was the open sky's.

* **Decision 0476** (under `rendering/fellow/lights/projectors_in_gi`, on): SDFGI's direct-light pass multiplies a
  dynamic sun's light function into its light — the function's plane in the directional light's unused area-light
  fields, its texture repeated at a mip by the cell's size.

## Checks

* Lavapipe (`benchmarks/tools/light_function/sun_gi.gd`, `benchmarks/tools/ies/ies_gi_compare.py`): a uniform function
  of half the light (0.503), every pixel 0.5016 of the picture without it, the pixels lit by the bounces alone 0.501
  (1.000 with the setting off).
* The regression suite's new scene `sun_gi` (a court under a pergola's stripes).
* The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one
  level).

## Also

* Decision 0475 (milestone 323's, committed before): a light's projector or an AreaLight3D's texture replaced when
  only the light held the old one printed `Parameter "t" is null` (stock Godot); fixed.

## Not done

* VoxelGI (its light is made again only when a light moves: a drifting function would freeze) and the Mobile renderer.
* The RTX: the fetch a cell not timed.

## Next

1. Milestone 323 on the RTX (queued as job m323a): milestone 314's two decisions in the osteria, the costs of the IES
   profiles, of a SubViewport projector and of the sun's light function.
2. A sun's light function in the Mobile renderer.
3. Areas not worked on since m293: GI's thin geometry and small rooms, hair as strands by default, vegetation near the
   camera.

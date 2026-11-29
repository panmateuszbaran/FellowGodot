# FellowEngine — milestone 283 report (the blades in the gusts)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0423. Run on lavapipe alone (no GPU).

* Milestone 282's grass blades swayed by one wind for the whole meadow (the velocity at the camera, sent to every cell).
  They now read the wind the scene shader reads — FellowWeather's block and gust texture — and bend as
  `fellow_wind_offset()` bends a plant: the gust at each tuft's root, the force from the speed's square, the bend
  `strand_bend` (0.3, as `WIND_BEND`) softly limited, a sway at the blade's frequency, the tuft's phase; the last frame's
  wind for the motion vectors. Gusts roll over the blades as over the `fellow_wind` meshes.
* `FellowTerrainFoliage.strand_sway` (an hour old) is replaced by `strand_bend`; the terrain sends no wind to its cells.
* `terrain_check.gd --grass_strands=20 --wind=12`: the tufts lean along the wind by the gust at their place (about 9 cm
  at the tip of a full blade). Figure `docs/showcase/grass_strands_wind_m283.jpg`. The regression suite 49/49 exact.

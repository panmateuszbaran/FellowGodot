# 0423 — The grass's blades sway in FellowEngine's wind as its plants do

Status: **KEEP** (wherever `FellowTerrainFoliage.strand_range` is on) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/effects/fellow_strands.glsl` (`grass_wind_top()`: the weather block's wind and
the gust texture, bindings 14 and 15), `effects/fellow_strands.{h,cpp}`, `modules/fellow_world/fellow_terrain_3d.*`
(`FellowTerrainFoliage.strand_bend` in place of milestone 282's `strand_sway`; the cells' per-frame wind removed) ·
Check: `bench/terrain_check.gd --foliage=1 --grass_strands=20 --wind=12` on lavapipe

## Problem

Decision 0422's blades swayed by one wind for the whole meadow: the `FellowWind3D` velocity at the camera, sent from the
main thread to every cell when it changed, as two sines. A material with `render_mode fellow_wind` (decision 0125: the
showcase's plants, trees, the meadow's cards) bends with the force at its place — a tiling gust field laid along the wind
and travelling with it, so gusts roll over a meadow in waves — and sways at a frequency of its size. Next to such
meshes (beyond the blades' range, or a field's cards) the blades moved differently.

## Change

The blades read the wind the scene shader reads (`FellowWeather`'s block: direction, speed, gustiness, the gusts'
offset and size, the wind's clock, this frame's and the last; the gust texture) and bend as `fellow_wind_offset()`
bends a plant's top: the gust at the tuft's root, the force from the speed's square, the bend `strand_bend` × force
softly limited (as `WIND_BEND`), swaying along at a frequency of the blade's height and a little across, at the tuft's
phase (a tuft moves together, each blade a little off it); the tip's displacement grows with the square along the blade,
which keeps its length (as a stem). The last frame's wind gives the motion vectors. `FellowTerrainFoliage.strand_sway`
(milestone 282, an hour old, unused) is replaced by `strand_bend` (0.3, the scene shader's default bend); the terrain
no longer sends a wind to its cells each frame.

## Checks (lavapipe, `terrain_check.gd`, the view 1.5 m over the grass)

Without wind against a `FellowWind3D` of 12 m/s (its default gustiness), the same frame: the tufts lean along the wind,
each by the gust at its place (684 pixels differing by more than 8 levels; figure
`docs/showcase/grass_strands_wind_m283.jpg`, without on the left, a crop near and the transition to the meshes far).
At 12 m/s the force is 1.44 and the bend at the tip 27 % of a blade's height (0.3 × 1.44 limited as the scene shader
limits it), about 9 cm for a full blade; the sway about it a quarter of that. The regression suite: 49 of 49 exact.

## Decision

KEEP: the meadow's blades and its plants sway in the same wind and gusts.

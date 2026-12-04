# FellowEngine — milestone 316 report (lights' projectors in the volumetric fog)

Status: **FINAL** (2026-12-04). Branch `fellow/geometry`. Decision 0468. In the cloud (lavapipe); no GPU for now.

Milestone 315 gave omni and spot lights IES profiles through their projectors — on surfaces. Godot's volumetric fog
lights its froxels with the same lights and ignored their projectors, so a profiled downlight lit the fog round it as a
bare bulb: a ball of light filling a hazy room while the floor showed the profile's cone.

* **Decision 0468** (`rendering/fellow/lights/projectors_in_fog`, on): the fog's light pass reads an omni or spot
  light's projector in each froxel's direction, as the opaque pass does — the decal atlas bound to the fog (its sets
  made again when the atlas grows), an omni light's dual paraboloid, a spot light's frustum. Lights without a projector
  skip it; with decision 0467 a projector needs no shadow, in the fog either. Off, or FellowEngine off: stock's fog.

## Checks

* Lavapipe (`benchmarks/tools/ies/ies_fog.gd --halves`): a light whose profile is half its peak below its horizontal
  plane, seen from its height, so that every view ray under the horizon stays under the plane — the fog there 0.507
  (omni) and 0.505 (spot) of the fog without the setting, 0.503 expected (0.5 in 8-bit sRGB); over the horizon 0.995 and
  1.004.
* The lab's room: the downlight's fog a cone with its faint uplight instead of a ball, the spot light's beam the
  wall-washer's asymmetric throw.
* The image regression suite with the release template: 65 of 65 as their goldens (the new scene `ies_fog` in the base
  group).

## Not done

* The RTX: the fog's cost (a matrix product and a filtered fetch a froxel for each projector light reaching it) is not
  timed.
* SDFGI's and VoxelGI's light passes still ignore projectors.

## Next

1. On the RTX when it may be used: milestone 314's two decisions in the osteria, a profiled light's cost on surfaces and
   in the fog.
2. The local maps' shadow passes (0.6 ms more than the atlas's in the osteria).
3. Areas not worked on since m293: GI's thin geometry and small rooms, hair as strands by default, vegetation near the
   camera.

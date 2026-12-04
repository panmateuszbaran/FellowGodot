# FellowEngine — milestone 317 report (lights' projectors in the global illumination)

Status: **FINAL** (2026-12-04). Branch `fellow/geometry`. Decision 0469. In the cloud (lavapipe); no GPU for now.

Milestones 315 and 316 gave omni and spot lights IES profiles — through their projectors — on surfaces and in the
volumetric fog. The global illumination still lit its cells with the bare lights, so a profiled light's bounces were
a bulb's: in a room under a downlight that sends half its light up, the walls lit by the profile and the bounce light
off them as if it sent all of it everywhere.

* **Decision 0469** (`rendering/fellow/lights/projectors_in_gi`, on): SDFGI's direct-light pass and VoxelGI's light
  passes read the light's projector from the decal atlas as the opaque pass does. They have no light matrices, so the
  light's axes in their space, a spot light's angle and the projector's rectangle travel in the area-light fields omni
  and spot lights leave unused (with a flag written for every light: stock leaves those fields as whatever they held).
  One shared function (`fellow_projector_inc.glsl`) for both.

## Checks

* Lavapipe (`benchmarks/tools/ies/ies_gi.gd`, `ies_gi_compare.py`): a room whose every surface is under the light's
  plane, the profile half the light's peak there, so that a GI that follows the profile gives half the picture without
  it: with the setting on 0.501-0.502 for SDFGI and VoxelGI, omni and spot lights (the 5th-95th percentiles within
  0.486-0.511); stock's GI 0.57-0.70 (the bounce light the unprofiled light's).
* The regression suite's new scene `ies_gi` (SDFGI; the same picture in two runs). The suite's wall-washer profile made
  consistent at its nadir (a pinched point under the light before); `ies_lights` and `ies_fog` blessed again, looked at.
* The image regression suite with the release template: 66 of 66 as their goldens.

## Not done

* The RTX: the passes' cost (a fetch a cell for each profiled light) is not timed.
* LightmapGI's bake ignores projectors.

## Next

1. On the RTX when it may be used: milestone 314's two decisions in the osteria, the profiled lights' cost.
2. The local maps' shadow passes (0.6 ms more than the atlas's in the osteria).
3. Areas not worked on since m293: GI's thin geometry and small rooms, hair as strands by default, vegetation near the
   camera.

# FellowEngine — milestone 414 report (the light grid on Compatibility: every light in view)

Status: **FINAL** (2026-12-13). Branch `fellow/geometry`. Decision 0571. The cloud container and the laptop's RTX 5070
Ti (Windows, NVIDIA's OpenGL 3.3).

## What

Milestone 412's RTX check found the next gap of the Compatibility renderer: a scene with many lights. FellowBench's
Lights Lab, a street lit by 240 omni and spot lights, was nearly black there. Stock Compatibility draws:
* at most 32 lights of each kind a frame, the first the scene's cull finds rather than the nearest;
* at most 8 of each kind on an object, chosen by distance to its centre: a long road's lights are halfway down it.

`rendering/fellow/lights/compatibility_light_grid` (off, start-up) draws them all, the way Forward+ does:
* **The lights without a shadow this frame**, up to 1,024, go into a texture of their data. A grid of the screen's
  tiles (about 32 pixels) holds a bit mask of the lights reaching each, with 128 depth bins giving each depth's first
  and last light. A lit material's base pass reads its pixel's lights from it, with the same terms as stock's loop.
* **The frame's light blocks** hold the nearest 32 lights of each kind instead of the first found. The volumetric fog
  and the objects' own lists read them.
* **A light with a shadow** lights, in its pass, every object its range reaches, not only the objects the cull paired
  with it.

Lights baked static or lighting only some layers, and materials lit per vertex, keep stock's per-object lists. A draw
whose textures leave no two units of the fragment stage draws as stock too.

## Measurements

**Pictures** (lavapipe, Compatibility with every option against Forward+'s golden):

| scene | without the grid | **with it** |
|---|---:|---:|
| `many_lights` (new: 160 lights along a street, its road and façades one mesh each) | 62.903 | **0.175** |
| `lights` | 1.857 | **1.785** |
| `soft_lights`, `spot_shadows`, `ies_lights`, `materials`, `shadows` | identical | identical |

* `many_lights`: no pixel more than 16 levels from Forward+'s, against 129 293 without the grid.
* `lights` changes only in its reflection probe's faces. The probe renders no shadows; stock drew a shadowed light's
  pass there with the shadow index left from the camera's render, and the grid draws the light without a shadow, as
  Forward+ does.
* At 16 texture units, the same pictures.

**The RTX:** the suite's 89 Compatibility pictures (`compatibility_grid`'s and `many_lights` new) within 1.81 levels of
the
cloud's, no errors. `many_lights` on the RTX: 62.88 levels from the RTX's own Forward+ picture without the grid, 0.22
with it (0.12 from the cloud's).

**Cost on the RTX** at 1920x1080 (FellowBench, every other Compatibility option on, 3-4 runs after a 60 s heat soak):

| lab | without the grid | **with it** | Forward+ |
|---|---:|---:|---:|
| `lights` (240 omni and spot lights) | 1.085 (a picture missing most) | **2.739** | 2.324 |
| `blend` | 1.789 | 1.777 | 2.095 |
| `pbr` | 1.475 | 1.544 | 2.322 |

* Milliseconds of GPU time, the mean of 3-4 runs; `lights`' spread 6-8 % from run to run, the others' under 1 %.
* `lights` with the grid draws what Forward+ draws: its four views 2.1-2.5 levels from Forward+'s at 720p, against
  34-99 without it. It costs 0.4 ms more than Forward+ there; its draws go from 63 to 76 (the shadowed lights' passes
  on the objects they reach).
* `pbr` (a few positional lights): 0.07 ms, its pictures unchanged. `blend`: no change.

**The suite in the cloud:** 191 scenes (11 new: `many_lights` in `base` and `compatibility_all`, the groups
`compatibility_grid` and `compatibility_grid_units`), 189 identical to their goldens and `gi_cover` 1 level off in
0.08-0.1 % of its pixels in `base` and `sdfgi_gather` (SDFGI's known variation); the release template's pictures
identical to the editor build's; no errors; 67 minutes.

**Found:** with the grid a shadowed light reaches objects stock never paired with it. In the Lights Lab that shows one
column lit at a grazing angle by a shadowed spot light in horizontal bands, on the RTX and on llvmpipe alike, where
Forward+ draws it clean. They are stock Compatibility's: without the grid, its limits raised so that the cull pairs the
light with the column (`max_renderable_lights` 256, `max_lights_per_object` 32), llvmpipe draws the same bands.

## Next

* **Compatibility's positional shadow bias** (the bands above), against Forward+'s.

* **Area lights in the grid**, and in the volumetric fog.
* **The volumetric fog's lights from the grid**: it reads the blocks' 32 of each kind.
* **Defaults (the owner's call):** whether the Compatibility options should be on by default.

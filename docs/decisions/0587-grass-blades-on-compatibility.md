# 0587 — the terrain's grass blades on the Compatibility renderer

Status: **KEEP** (the foliage kind's `strand_range`, as on the other renderers) · Branch `fellow/geometry` · Code:
* `modules/fellow_world/fellow_terrain_3d.{h,cpp}`:
  * a kind's blades mesh and material;
  * a cell's tufts as a MultiMesh;
  * the blades' shader;
  * the warning.

Check: the regression suite's `compatibility_blades` group, and `blades` in the `compatibility` and
`compatibility_multiscatter` groups.

## Problem

`FellowTerrainFoliage.strand_range` (decision 0422) draws a foliage kind near the camera as tufts of grass blades.
FellowEngine's strand rasterizer draws them, a compute pipeline. The kind's meshes are hidden within that range by their
per-instance ranges, and come in over the last fifth of it.

Milestone 386 (decision 0543) brought the instance ranges to Compatibility. The blades stayed off there, because the
renderer has no compute shaders. A kind with blades drew its meshes, with a configuration warning. The suite's
`blades` scene drew 0.3 m boxes where Forward+ draws grass: 3.48 levels from Forward+ with every Compatibility option.

## Change

No option: a kind with a `strand_range` asks for its blades, as on the other renderers.

* **The tufts.** On Compatibility a cell's tufts become a MultiMesh of its own, made when the cell is made. Each tuft is
  an instance:
  * its transform holds the tuft's root (the origin, world) and its up and scale (the Y axis);
  * its custom data holds the tuft's 24-bit seed in three bytes (Compatibility keeps custom data in half floats).

  The MultiMesh has the tufts' box as its own and casts no shadow. A cell farther than the range from the camera is
  left out by its visibility range.
* **The blades.** Each instance draws a mesh shared by every kind with the same number of blades: a ribbon of 4
  segments a blade. The vertex shader makes each blade as decision 0422's `strand_ref()` and `strand_at()` do, from the
  same hashes and in the same order: its root in the tuft's disc, its height, its lean, its quadratic curve. The blades
  are the strand rasterizer's, at the same pixels.
* **The coverage.** The ribbon is drawn a few pixels wide about the blade's line. The fragment shader gives each pixel
  the coverage the rasterizer gives it:
  * the blade's true width, box-filtered over at least 1.2 pixels along the screen's minor axis;
  * its area kept;
  * the tips' fade and the band's.

  The pixels are blended over the scene. Optical depths summed and turned into an opacity, as the rasterizer composites
  them, give the same opacity as blending.
* **The light.** The strands' model with grass's parameters, the hair ribbons' `light()`: Kajiya-Kay's diffuse, dull
  broad highlights, light through the blade from behind. The root's and the layer's occlusion are applied to the sky's
  light.
* **The meshes.** They are hidden within the band's middle by their instance ranges, as on Mobile (decision 0542): this
  renderer has no dithered fades.
  * The shadow-only instance of the meshes within the blades' range is not made here. Compatibility applies the ranges
    in the camera's passes only (decision 0543), so the meshes' own instance casts every instance's shadow.

The kind's configuration warning is given only where the instance ranges are missing: FellowEngine's geometry off, or
Forward+ without MultiMesh culling.

**Not drawn on Compatibility:** the wind's sway (decision 0423), `FellowFoliagePusher3D`'s pushing and the trampling.
The scene shader's wind is not applied to a shader that places its own vertices, and the blades' shader cannot read the
wind's state.

## Measurements

`blades` against Forward+'s golden (lavapipe), 512 × 288, levels mean (pixels more than 16 levels off):

| Compatibility | before (the boxes) | **after** |
|---|---:|---:|
| every option | 3.48 | **1.37** (3 468) |
| `compatibility_multiscatter`'s options | 4.65 (15 645) | **2.70** (4 403) |
| stock | 22.69 (89 221) | **19.40** (86 413) |

The blades stand where Forward+'s stand, the same shapes. Stock Compatibility's figure is its known brightness of a
sunlit scene with shadows (decision 0552).

**What is left: the blending.** A variant of the scene with black blades shows the pixels' coverage as the ground's
darkening. Compatibility's blades darken the ground about twice as much as Forward+'s, at every distance. Each pixel's
coverage is the same, but Compatibility blends a transparent draw into the picture after its tone mapping and sRGB
encoding. Blending a dark blade over a light ground in sRGB darkens it about 2.2 times as much as in linear light, and a
light tip brightens it less. Decision 0559 sums the opaque pass's lights in linear light, but the transparent pass still
blends encoded colours, for every transparent material. That is the next change.

No GPU here, so the cost is counted, not measured: a tuft is 56 bytes of instance data (its transform and its seed) and draws its blades × 8
triangles; each blade covers a ribbon about 3 pixels wide, as many as the rasterizer visits.

The suite: 272 of 274 scenes (2 new: `blades` in the `compatibility` group and the `compatibility_blades` group;
`compatibility_multiscatter`'s `blades` blessed again) identical to their goldens, `gi_cover` 1 level off in 0.08 % of
its pixels in `base` and 0.67 % in `sdfgi_gather` (SDFGI's known variation); every other picture unchanged; the release
template's pictures identical to the editor build's (`sdfgi_gather`'s `gi_cover` the same 1 level); no errors; 88
minutes.

## Decision

KEEP.

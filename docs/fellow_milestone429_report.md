# FellowEngine — milestone 429 report (the terrain's grass blades on Compatibility)

Status: **FINAL** (2026-12-15). Branch `fellow/geometry`. Decision 0587. The cloud container; no GPU.

## What

`FellowTerrainFoliage.strand_range` draws a foliage kind near the camera as tufts of grass blades (decision 0422).
FellowEngine's strand rasterizer, a compute pipeline, draws them on Forward+ and Mobile. The Compatibility renderer has
no compute shaders, so it drew the kind's meshes instead, with a warning. The suite's `blades` scene showed boxes there:
3.48 levels from Forward+ with every Compatibility option.

**The change (decision 0587).** Compatibility draws the blades. No option is needed: the kind's range asks for them.
* Each cell's tufts are a MultiMesh. Each tuft is an instance of a mesh of ribbons, 4 segments a blade, shared by kinds
  with the same number of blades. The instance's transform holds the tuft's root, up and scale; its custom data holds
  the seed.
* The vertex shader makes each blade as the rasterizer does, from the same hashes: the same blades at the same pixels.
* The ribbon is a few pixels wide. Each pixel gets the rasterizer's coverage (the blade's true width, box-filtered over
  at least 1.2 pixels) and is blended over the scene, lit with the strands' light model.
* The meshes are hidden within the range by their instance ranges, switching on at the band's middle as on Mobile.

Not drawn on Compatibility: the wind's sway, the pushers and the trampling.

## Measurements

| `blades`, levels from Forward+ | before (boxes) | **after** |
|---|---:|---:|
| every Compatibility option | 3.48 | **1.37** |
| `compatibility_multiscatter`'s options | 4.65 | **2.70** |
| stock Compatibility | 22.69 | **19.40** |

The blades stand where Forward+'s stand, with the same shapes.

**What is left is the blending.** With black blades, Compatibility's darken the ground about twice as much as Forward+'s,
at every distance. The coverage is the same; the blend is not. Compatibility blends transparent draws after its tone
mapping and sRGB encoding, which darkens about 2.2 times as much as blending in linear light. The opaque pass already
sums in linear light (decision 0559). The transparent pass does not, for any transparent material: that is next.

**Cost:** not measured, no GPU. A tuft is 56 bytes of instance data and draws its blades × 8 triangles; each blade is a
ribbon about 3 pixels wide.

**The suite:** 272 of 274 scenes (2 new: `blades` in the `compatibility` group and the `compatibility_blades` group;
`compatibility_multiscatter`'s `blades` blessed again) identical to their goldens, `gi_cover` 1 level off in 0.08 % of
its pixels in `base` and 0.67 % in `sdfgi_gather` (SDFGI's known variation); every other picture unchanged; the release
template's pictures identical to the editor build's (`sdfgi_gather`'s `gi_cover` the same 1 level); no errors; 88
minutes.

## Next

* **Linear blending of Compatibility's transparent pass** (every transparent material; `blades` among them).
* **FellowHair3D's ribbons on Compatibility** (`hair_strands`, 1.26): the ribbons' pixel size reads the projection's y
  scale, which is negative there, so the ribbons are drawn at their true sub-pixel width.
* **FellowGasVolume3D on Compatibility** (`fire`, 1.9).

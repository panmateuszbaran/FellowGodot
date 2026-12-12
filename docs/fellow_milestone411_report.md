# FellowEngine — milestone 411 report (the volumetric fog on Compatibility)

Status: **FINAL** (2026-12-12). Branch `fellow/geometry`. Decision 0568. The cloud container; no GPU.

## What

Stock Godot draws the environment's volumetric fog on Forward+ only. On the Compatibility renderer, the renderer of the
web and of older phones, a foggy scene loses it all. After milestones 404-408 the fog was the widest gap left there:
`sun_shafts` was 25.7 levels from Forward+ and `materials` 14.6.

`rendering/fellow/post/volumetric_fog/compatibility` (off, start-up) draws it. Forward+ makes its fog in compute passes,
which Compatibility does not have. Here the same froxel volume (82 × 50 × 64 at 16:9) is made with fragment passes,
its slices side by side in an atlas:
* **One pass lights the froxels** as Forward+'s density pass does:
  * the fog's density, albedo and emission;
  * the directional lights with their shadows;
  * the sun's light function;
  * the ambient light and the sky.

  Each froxel averages two of the Halton offsets Forward+'s temporal reprojection steps through.
* **Two passes blur them** with Forward+'s Gaussian.
* **Six passes integrate them along depth**, an inclusive scan composing in-scattering and transmittance.

The scene shader and the sky read the result as Forward+ reads its 3D texture. A coloured background gets the fog too.

On the way, a light function's mip levels on Compatibility were found to be brighter than the other renderers': they
were made by `glGenerateMipmap`, which averages decoded values, while the other renderers read the texture's own levels,
averaged as stored. The fog reads far levels, so its shafts came out 5 levels too bright. The array now copies the
texture's own levels.

## Measurements

Compatibility against Forward+'s goldens, with every other Compatibility option on:

| scene | without | with |
|---|---:|---:|
| `sun_shafts` | 25.667 | **0.364** |
| `materials` | 14.631 | **1.709** |
| `ies_fog` | 8.688 | 7.621 |

* `materials`' rest is Forward+'s SSR, SSAO, SSIL and glow.
* `ies_fog` lacks its spot lights' cones: positional lights are not in the fog yet.
* Its variants:
  * with the ambient light injected and an emission: 2.2 levels;
  * with depth fog as well: 0.9.
* The same pictures with 16 texture units.
* `sun_function` (the light function on surfaces) moves from 0.815 to 0.757 levels from Forward+ with the light
  function's own mip levels.

**The suite.** 180 scenes (`compatibility_fog`'s 3 new; `compatibility_all`'s `materials` and the two `sun_function`
pictures of the light function groups re-blessed, the latter 1 level off in a fifth of their pixels from the light
function's mip levels), the other 174 identical but `gi_cover`, 1 level off in 0.08 % of its pixels (SDFGI's known
variation); the release template's pictures identical to the editor build's; no errors; 81 minutes in two parts on the
container's two cores. A first run had the sky's fog as a uniform branch in its shader, which left one pixel of
`compatibility_all/shadows` (no fog) 1 level off; as a specialization drawn only with fog it is identical.

**Cost:** not measured, no GPU. Nine passes over a 656 × 400 atlas a frame, and two atlas reads a fragment.

## Next

* **The omni and spot lights in the fog** (`ies_fog`). They come from the scene's light blocks. The shadowed ones need
  their shadow textures, a pass each, and their projectors.
* **Defaults (the owner's call):** whether the twelve Compatibility options should be on by default.

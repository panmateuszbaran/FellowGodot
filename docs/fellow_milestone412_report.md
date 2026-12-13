# FellowEngine — milestone 412 report (Compatibility on the RTX; its specializations as 64-bit constants)

Status: **FINAL** (2026-12-13). Branch `fellow/geometry`. Decision 0569. The cloud container and the laptop's RTX 5070
Ti (Windows, NVIDIA's OpenGL 3.3, driver 617.14).

## What

Milestones 391-411 gave the Compatibility renderer twelve options that bring its pictures close to Forward+'s. Every one
was checked in the cloud only: Mesa's llvmpipe, a Linux build made with GCC. Milestone 412 is the first time they ran on
a real GPU, in a Windows build.

**The check found a bug.** Of the suite's 79 Compatibility pictures, 64 matched the cloud's within 2 levels. Fifteen
did not, up to 59.6 levels off:
* the light functions were missing;
* the area lights were white;
* the decals were missing;
* the volumetric fog was over the sky only.

Debug builds showed the same arrays, mip levels and uniform blocks on the RTX as on llvmpipe. The cause was in the
generated shader headers. `gles3_builders.py` wrote a shader's specializations as an unscoped enum. On MSVC such an
enum is an `int`:
* the values from bit 32 on (area textures, light functions, the light accumulation, decals, linear output, the fog)
  were truncated to 0;
* bit 31 (projectors) became `INT_MIN`, which set every higher bit once widened to 64 bits.

GCC's enum is 64-bit, so the cloud never saw it. Every Windows build since milestone 399 had it, and warned about it
(C4309) without anyone reading the warning.

**The fix (decision 0569):** the builder writes the specializations as `static constexpr uint64_t` constants. The names
and values are the same.

## Measurements

**Pictures, the RTX against the cloud** (the 79 Compatibility pictures of the regression suite, mean levels):

| | before | after |
|---|---:|---:|
| worst picture | 59.6 | **1.81** |
| within 0.5 levels | 47 | 66 |
| within 2 levels | 64 | **79** |

What remains is the GPU's own rasterization and rounding: Forward+'s 51 base pictures on the RTX are 0.29 levels on
average from lavapipe's goldens, 2.6 at most. The RTX's Compatibility pictures are as far from its Forward+ pictures as
the cloud's are from the cloud's, scene by scene, within half a level mostly. No errors.

**Cost on the RTX** at 1920x1080 (FellowBench's procedural labs, 3-4 runs each after a 60 s heat soak):

| lab | Compatibility | + the fog | + the other 11 options | + all 12 | Forward+ |
|---|---:|---:|---:|---:|---:|
| `blend` (with volumetric fog) | 1.123 | 1.310 (+0.19) | 1.395 (+0.27) | 1.750 (+0.63) | 2.087 |
| `pbr` (no fog) | 1.162 | 1.166 | 1.478 (+0.32) | 1.484 (+0.32) | 2.331 |

* Milliseconds of GPU time, the mean of 3-4 runs; their spread under 1.5 % but for `blend`'s eleven options (4 %).
* With everything on, Compatibility still takes 16 % (`blend`) and 36 % (`pbr`) less GPU time than Forward+.
* The fog alone is 0.19 ms in `blend`. With the other options on it adds 0.36 ms: not looked into yet.
* **The `lights` lab is not comparable.** It is a street with 240 omni and spot lights. Its pictures on Compatibility
  are nearly black, with or without the options (99 levels from Forward+'s, against 2-9 for the other labs with the
  options). Stock Compatibility draws at most 32 omni and 32 spot lights a frame
  (`rendering/limits/opengl/max_renderable_lights`), the first the cull finds rather than the nearest, and at most 8
  of each per object, the nearest to its centre (the road is one 240 m box). Its times
  (0.54 ms without the options, 0.79 ms with them, Forward+ 2.30 ms) are of a picture with most lights missing, and
  vary by 10 % from run to run at 1,200 frames a second.

**Pictures at 720p** (`blend` and `pbr`, 11 views, Compatibility against Forward+ on the RTX): 16-39 levels without the
options, 2.2-8.6 with them.

**The suite in the cloud:** 180 scenes, 179 identical to their goldens and `gi_cover` 1 level off in 0.08 % of its
pixels (SDFGI's known variation); the release template's pictures identical to the editor build's; no errors; 65
minutes.

## Next

* **The omni and spot lights in the volumetric fog** (milestone 413, done on `wip/m413`): `ies_fog` 7.6 → 0.87 levels.
* **Many lights on Compatibility.** The `lights` lab shows the next gap: a scene with more than 32 lights of a kind
  loses the rest, and an object gets 8 at most. A light grid in textures, read per pixel as Forward+'s clusters are,
  would fit Compatibility's limits (no storage buffers, 16 texture units on the web).
* **Defaults (the owner's call):** whether the Compatibility options should be on by default. They now draw the same on
  the RTX as in the cloud.
* **FellowBench's Sponza and Bistro** do not load in the laptop's checkout (their glTF imports are stale), so only the
  procedural labs were measured. Importing them again needs the editor on the laptop.

# 0591 — the Compatibility renderer's weather noise read from the ripple texture

Status: **KEEP** (`shading/compatibility_weather_noise`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/shaders/scene.glsl`: `FELLOW_WX_NOISE` reads the ripple texture's alpha where its pass has been drawn
  (`FELLOW_WX_NOISE_TEXTURE`);
* `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`: the ripple pass drawn once for weather without rain, the block's flag,
  the define;
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_weather_noise` group.

## Problem

The weather on surfaces (decisions 0124-0140) shapes its puddles, drying patches, thin snow's patches and frost with a
value noise. Forward+ and Mobile read it from the alpha of FellowRain3D's ripple texture, at a mip level chosen from the
pixel's footprint. Far away they read a blurred noise.

Compatibility computes the same noise (decision 0548): the same hash and lattice, no texture, no sampler. For a mip
level it lowers the noise's contrast toward its mean, by the contrast measured over the texture's levels. That keeps the
variance right but not the pattern: far away its pattern stays sharp. `snow_patches` was 1.36 levels from Forward+ with
every Compatibility option, nearly all of it at the patches' ragged edges in the distance.

Milestone 393 (decision 0550) has since given Compatibility the ripple texture. Its pass writes the same noise into
the alpha at level 0, and its mip levels are generated. The sampler is declared and bound whenever the weather is on.
But the pass is drawn only while it rains, so snow scenes had no texture.

## Change

`rendering/fellow/shading/compatibility_weather_noise` (off, read at start-up; needs float colour targets):
* **The ripple pass is drawn once** when the weather is on surfaces and it does not rain (at rain 0: still water,
  and the noise in the alpha). With rain it is drawn as before.
* **The block** says the texture is there (`ripples.w`).
* **`FELLOW_WX_NOISE`** reads the texture's alpha at the asked level where it is there. Elsewhere it computes the noise as
  before. It is a global define, so without the option the shader is stock's after preprocessing.

## Measurements

Every base scene on Compatibility (llvmpipe) with every other Compatibility option (decisions 0588's and 0590's
included), against Forward+'s goldens (lavapipe), levels mean (pixels more than 16 levels off):

| scene | before | with this option |
|---|---:|---:|
| `snow_patches` | 1.364 (1 327) | **0.565** (0) |
| `snow_tracks` | 0.163 | 0.157 |
| `snow` | 0.295 | 0.290 |
| `rain` | 0.281 (max 9) | 0.281 (max 4) |
| `ripples` | 0.190 | 0.188 |

* **No scene moved further**, and 55 of the 60 are identical. The mean without the GI scenes goes from 0.575 to 0.560.
* **`snow_patches`**: the patches' edges are smooth in the distance, as on Forward+.

The suite's new `compatibility_weather_noise` group has `snow_patches`, `snow`, `snow_tracks`, `rain` and `ripples`
with every Compatibility option.

No GPU here, so the cost is counted, not measured:
* in a scene with weather but no rain, the ripple texture (256 × 256 half floats with its mip levels, 0.7 MB), drawn
  once;
* a texture read in place of four hashes for each of the noise's lookups.

The suite: 290 of 291 scenes (5 new: the `compatibility_weather_noise` group) identical to their goldens and `gi_cover`
1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the weather's scenes in
the other Compatibility groups included; the release template's pictures identical to the editor build's; no errors; 92
minutes.

## Decision

KEEP, off by default as the other Compatibility options are. It changes the image of every scene with weather on its
surfaces.

Decision 0548 rejected a noise texture because it would cost a sampler in every wet material. That sampler is the
ripple texture's, which decision 0550 already reserves there.

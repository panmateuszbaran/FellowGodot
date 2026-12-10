# 0550 — the rain's ripples on the Compatibility renderer

Status: **KEEP** · Branch `fellow/geometry` · Code: `drivers/gles3/effects/fellow_ripples.{h,cpp}` and
`drivers/gles3/shaders/effects/fellow_ripples.glsl` (new), `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`,
`drivers/gles3/shaders/scene.glsl`, `servers/rendering/fellow_compatibility_wind.{h,cpp}`,
`modules/fellow_fluid/fellow_rain_3d.cpp` · Check: the regression suite (`base/ripples`, `compatibility/ripples`,
`compatibility_units/ripples` new; `compatibility/rain` blessed again)

## Problem

Decision 0548 brought the weather on surfaces to the Compatibility renderer without the rain's ripples. On Forward+ and
Mobile a compute kernel (`fellow_rain.glsl`, decision 0124) writes them every frame while it rains: rings spreading
from drops on standing water. It writes into a tiling texture (256 x 256, half floats) and reduces its mip levels in
shared memory. Compatibility has no compute, so its puddles lay still under the rain.

## Change

* **The kernel as a pass** (`GLES3::FellowRipples`). A full-screen triangle draws level 0 of a 256 x 256 RGBA16F
  texture that tiles: rg the water's slopes, b its height, a the puddles' noise, as the kernel writes them. Each texel
  walks the same 3 layers x 9 neighbouring cells. `glGenerateMipmap` makes the levels, 2 x 2 means as the kernel's.
* **The drops on the CPU.** The kernel works out each of its 75 cells' drop once per group, in shared memory: the age,
  whether one fell, the position's hashes. The pass gets these from the CPU, computed by the same expressions in
  single precision, with each layer's shift, as uniforms.
* **When it runs.** At the scene's start, once for each step of the rain's clock (a frame's viewports and probes share
  it), while it rains and once more as it stops, so the water stills. It is made with the first rain. It needs float
  colour targets (`EXT_color_buffer_float` on OpenGL ES and WebGL 2); without them the puddles lie still, as before.
* **Reading it.** Wet materials read the texture on the fourth unit from the top (`texunit:-1028`, decision 0547), with
  `FELLOW_WX_RIPPLES` (decision 0548's macro). The block's rain, tile and strength are filled as Forward+'s. A draw
  now needs two free fragment units beside its textures and stock's, where decision 0548 needed one.
* **FellowRain3D** hands the rain, the clock, the tile and the strength to `FellowCompatibilityWind`. Its warning on
  Compatibility now names the snow's tracks alone, and only when tracks are on.

## Measurements

`ripples` (new) is a puddle close up, with full puddles under a full rain and a bright wall beyond. Each renderer's
ripple effect is its picture less the same scene with `rain` 0 (the puddles still), on llvmpipe and lavapipe:

| | Forward+ | Compatibility |
|---|---:|---:|
| pixels the ripples change by more than 2 levels | 1 738 | 2 093 |
| of Forward+'s, also changed on Compatibility | — | **1 598** (92 %) |
| correlation of the two effects (luminance) | — | **0.894** |

* **The rings** are in the same places, at the same sizes and ages. The drops come from the same hashes at the same
  clock. Compatibility changes slightly more pixels because its brighter lighting (stock's difference) gives the rings
  more contrast.
* **`rain`** is the wide view, where the rings are below a pixel's size. It moved by at most 3 levels, 0.021 mean, and
  was blessed again on Compatibility.
* **16 texture units** draw `rain` and `ripples` as the driver's units do.
* **The whole suite:** 119 scenes (`base/ripples`, `compatibility/ripples` and `compatibility_units/ripples` new; `rain`
  blessed again in both Compatibility groups), 118 identical, `base/gi_cover` 1 level off in 0.08 % of its pixels,
  within its known tolerance; the eleven scenes of `compatibility_units` equal to `compatibility`'s; 28 minutes.

**The cost is not measured** (no GPU). The pass is 65 536 texels x 27 cell tests a frame while it rains, plus the mip
levels: about what the kernel does, without its shared memory.

## Decision

KEEP. Rain on the web's renderer now ripples its puddles.

Rejected:
* **The noise read from this texture.** It would be exact, but it would tie the dry puddles' and the snow's patterns to
  a pass that runs only in the rain, and to float targets. The computed noise (decision 0548) stays.
* **An RGBA8 texture** for devices without float targets. The slopes would have to be encoded and quantized to 8 bits.
  Not done until such a device is seen.

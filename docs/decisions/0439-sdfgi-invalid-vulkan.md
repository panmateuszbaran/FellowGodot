# 0439 — Two invalid Vulkan uses in stock SDFGI; decision 0436's ingredients under the validation layer

Status: **KEEP** (fixes: valid usage everywhere; the frame on lavapipe 1 level off in under 1 % of the pixels of the
suite's two SDFGI scenes; on a GPU with R4G4B4A4 the occlusion is as before) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/environment/gi.cpp` · Tool: `showcase/tools/lost_gpu_repro.gd` (new) · Check: the
Khronos validation layer 1.3.275 (Ubuntu 24.04's) on lavapipe, synchronization and core validation; the regression
suite; GI Lab against the path tracer (decision 0438)

## Problem

Decision 0436's lost GPU on the RTX (a soft-shadowed omni light in the frame and the brazier's smoke drawn in the storm)
was left for the validation layer on the RTX: in the cloud the layer ran the showcase out of memory. Decision 0438 then
left SDFGI's bounces differing between lavapipe and the RTX.

## What the layer found

* **The showcase does not fit** the cloud's 7 GB on lavapipe (which holds the GPU's memory in RAM) with or without the
  layer: the storm's brazier view at 640 × 360 was killed at 6.0 GB both ways.
* **A small scene of the same ingredients** (`showcase/tools/lost_gpu_repro.gd`: the chandelier's light, 0.84 m, with
  shadows in a room; the brazier's gas through its own script in rain and wind; SDFGI and the storm's volumetric fog;
  the showcase's project settings — the virtual shadow maps, the screen gather, clouds, atmosphere): under
  synchronization validation (queue submissions too), 90 frames, **no hazard** — the light in its room, the brazier burning
  and the rain drawn together (figure `docs/showcase/lost_gpu_repro_m295.jpg`; the smoke still thin at 90 frames). What
  NVIDIA's hardware refused remains for the RTX (its layer, Nsight Aftermath).
* **Core validation**, two errors in every frame with SDFGI on (both gone with SDFGI off, both present with
  FellowEngine's renderer off — stock code):
  1. `VUID-vkCmdDispatch-viewType-07752`: SDFGI's probe pass (`sdfgi_integrate.glsl`) declares the sky as a `texture2D`
     unless `USE_RADIANCE_OCTMAP_ARRAY` is defined, and `GI::init()` defined `USE_OCTMAP_ARRAY` (a name nothing reads)
     when the sky's reflections are texture arrays — the desktop default. Its 2D variant sampled a 2D-array view: a view
     type Vulkan leaves undefined. The scene shader, the fog and the mobile renderer use the right name.
  2. `VUID-VkImageViewCreateInfo-None-02273` and `VUID-vkCmd*-magFilter-04553`: SDFGI's probe occlusion (`R16_UINT`
     data) is viewed as `R4G4B4A4_UNORM_PACK16` and filtered linearly — an optional format lavapipe has no features for
     (`B4G4R4A4` is the mandatory one).

## Change

`gi.cpp`: the define the shader tests; where `R4G4B4A4_UNORM_PACK16` cannot be sampled
(`texture_is_format_supported_for_usage`), the occlusion's view is `B4G4R4A4_UNORM_PACK16` with red and blue swizzled
back (its R bits are R4G4B4A4's B bits and the other way round). Where R4G4B4A4 is supported the view is as before.

## Measurements

* The repro under core validation afterwards: neither error (the layer's only remaining message, an unhandled SPIR-V
  capability, is this old layer not parsing ray queries, known from the suite's README).
* The regression suite: the four SDFGI pictures (`base/weather_gi`, `base/gi_cover`, `sdfgi_gather/*`) 1 level off in
  0.05-0.8 % of their pixels, slightly brighter on average (+0.11 of a level), along rounding contours; blessed. Every
  other scene exact, the template identical to the editor build.
* GI Lab against the path tracer on lavapipe (decision 0438): SDFGI in the room −0.74 → −0.75 stops, the first bounce
  +0.21 → +0.19, the gather 0.90 → 0.90 below the RTX's. lavapipe had sampled both views as meant: neither is the
  platforms' split.

## Decision

KEEP: valid Vulkan for every device, the sky's array sampled by the variant made for it, SDFGI's occlusion on devices
without R4G4B4A4. Whether either invalid use had a part in decision 0436 is for the RTX to tell (both ran every frame
with SDFGI; the lost GPU needed the sized light and the storm). Next on the RTX: `lost_gpu_repro.gd` and the showcase's
brazier view under the layer, then Nsight Aftermath.

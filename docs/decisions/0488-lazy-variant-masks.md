# 0488 — A lazy shader variant's vertex input mask read from its bytecode: the first frame 1.6 s → 0.5 s

Status: **KEEP (on)** (`rendering/fellow/frame/lazy_shader_variants_masks`; exact) · Branch `fellow/geometry` · Code:
`servers/rendering/rendering_device.{h,cpp}` (`fellow_shader_container_vertex_input_mask()`),
`renderer_rd/shader_rd.{h,cpp}` (`fellow_version_get_vertex_input_mask()`),
`forward_clustered/scene_shader_forward_clustered.cpp` (`ShaderData::get_vertex_input_mask()`),
`servers/rendering/fellow_settings.{h,cpp}` · Check: the rooftops' demo on the RTX (job m334a, with the hitch sampler);
GI Lab's first frame on lavapipe; the regression suite

## Problem

Milestone 333's hitch sampler (decision 0231) on the rooftops' demo with warm caches: the first frame takes 1.7-1.8 s,
the main thread on a CPU 94-95 % of it, 61-68 % of the samples in `ShaderRD::_fellow_create_lazy` →
`shader_create_from_bytecode_with_samplers` → the Vulkan driver's `shader_create_from_container`, 51-56 % in
`respv::Shader` (the SPIR-V re-specializer parsing and sorting each stage of a shader with specialization constants).

Decision 0061 (`frame/lazy_shader_variants`) leaves a cached shader's variants uncreated until first asked for. The
first frame's dirty surfaces then ask, one by one on the render thread, for the vertex input mask of every variant
their pipelines will use (`_mesh_compile_pipeline_for_surface` → `ShaderData::get_vertex_input_mask()`), before
queuing the pipelines' compilation on the worker threads — and the mask was read from the created shader, so each
variant was created there, serially: about 1.2 s of shader creation on the render thread while 24 worker threads
waited for the pipelines.

## Change

`frame/lazy_shader_variants_masks` (on): a variant not created yet gives its vertex input mask from its bytecode's
reflection (the shader container parsed, nothing created; `RenderingDevice::fellow_shader_container_vertex_input_mask()`,
any thread). The variant is created by the first pipeline compilation that needs it, on a worker thread, in parallel
with the others. A variant already created, or whose bytes do not parse, gives its shader's mask as before. The masks
are the same; `fellow_get_stats()["cost_shader_lazy_masks"]` counts those read from the bytes.

## Measurements

RTX, the rooftops' demo at 1080p, job m334a (milestone 333's showcase), the setting on and off alternating, three runs
each (the first run after the build compiled its shader cache: 6.4 s, left out):

| | off | on |
|---|---|---|
| the first frame | 1227, 1624, 1653 ms | 437, 541 |
| the first 20 frames | 2.5, 3.1, 3.1 s | 1.7, 2.0 |
| the hitch sampler's first frame | 1787 ms, the main thread on a CPU 95 % of it, 61 % in `_fellow_create_lazy` | 580 ms, 56 %; 30 % waiting in `ShaderRD::enable_group` (the virtual shadow maps' shader group, while the workers create variants) |
| the rest of the demo: median frame, p99 | 9.62-10.22, 15.6-17.4 ms | 9.67-9.74, 15.4-15.9 |

Lavapipe, FellowBench's GI Lab, one view, two runs of each alternating (warm cache): the start to the first frame
8441, 6186 → 7154, 5811 ms (on lavapipe the pipelines' own compilation, on two cores, is most of it).

The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one
level), the release template as the editor build.

## Decision

KEEP, on: exact, and the first frame a second shorter on the RTX. What is left of it: the virtual shadow maps' shader
group enabled in the first frame (waiting for the workers), and the next frames' pipelines (the warm-up's).

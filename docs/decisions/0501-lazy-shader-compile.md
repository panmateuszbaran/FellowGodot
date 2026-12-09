# 0501 — A shader compiled variant by variant on a cache miss

Status: **KEEP** (`rendering/fellow/frame/lazy_shader_compile`, on) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shader_rd.{h,cpp}` (`_compile_version_start()`, `_fellow_compile_variant_only()`,
`version_is_valid()`, `fellow_version_get_vertex_input_mask()`, `fellow_end_open_groups()`, `_compile_version_end()`,
`fellow_finalize()`), `renderer_compositor_rd.cpp` (`begin_frame()`), `servers/rendering/fellow_settings.cpp` · Check:
`benchmarks/tools/lavapipe/first_frames.gd` on lavapipe (Świetliki, its materials' shaders not in Godot's shader cache);
the image regression suite with every material's shader compiled from GLSL

## Problem

A material's shader that Godot's shader cache does not have — a material made or changed at run time, a game's first
start without the export's shader baker, the first run after an agent edits a prototype's materials — is compiled from
GLSL, every variant of each of its groups: in Forward+ 8 in the base group (the depth passes, the colour pass, their
ubershaders) and, once a scene uses SDFGI, VoxelGI or motion vectors, 20 in the advanced group — 28 a material in
Świetliki. Godot starts them all on the worker threads when the material's
code is set, and the first thread that asks for the shader — the render thread, checking that it is valid as it sets
the scene's surfaces up — waits for all of them, compiling itself the ones no worker has started (decision 0165). A
frame draws with a few. Milestone 343 found the showcase's first start on the RTX spending 65 % of its first frame
there (the people's materials, made at run time, with the worker threads busy compiling pipelines); on lavapipe
Świetliki's first frame with its materials' shaders not cached is 25-30 s against 11-13 s with them.

## Change

`frame/lazy_shader_compile` (on): on a cache miss each variant is compiled when it is first asked for
(`version_get_shader()`, a vertex input mask) by the thread asking — or waited for, if a worker has it. A shader counts
as valid once the first variant of each of its groups has compiled (an error in the shader's code shows there): 2 of
Świetliki's 28. Its
groups' tasks compile the rest as Godot's do, claiming the variants nobody has: launched at once with four worker
threads or more; with fewer — every thread busy, the frame's own variants among them — at the next frame's start
(`RendererCompositorRD::begin_frame()` → `fellow_end_open_groups()`), so that the frame setting the shader up compiles
only what it draws with. A group whose variants are all done is ended there as before (its version valid, saved to the
shader cache); at exit the groups left are finished and saved (`fellow_finalize()`, or the version's freeing).

A shader whose first variant fails is invalid as before (the default material takes its surfaces). One whose later
variants fail is left invalid with the variants it has (a frame may draw with them already): the passes that need the
others have no shader, and Godot's error is printed. Stock freed them all.

## Measurements

lavapipe, 2 vCPUs (two worker threads), Świetliki at 1280 × 720, its materials' shaders removed from the shader cache
before each run (the effects' kept), `first_frames.gd`, alternating:

| | the first frame | the 2nd | the 4th |
|---|---|---|---|
| as before | 24.9, 25.0, 26.7, 26.6, 30.2 s | | 35.1, 35.1, 37.2, 39.0, 41.7 s |
| compiled when asked for, the rest at once | 24.3, 25.0 s | | 34.4, 35.1 s |
| **the rest after the frame** (fewer than four threads) | **13.0, 12.7, 15.1, 13.2 s** | 31.7, 29.1, 34.7, 33.4 s | 33.1, 30.6, 39.4, 34.9 s |
| four worker threads on the two cores (`threading/worker_pool/max_threads`): as before | 25.4, 26.1 s | | 35.7, 37.3 s |
| four worker threads: the setting (the rest at once) | 26.0, 25.5 s | | 35.8, 35.9 s |

* Asked-for variants alone gained nothing while the rest compiled beside them: on two cores the first frame is bound by
  the processor, and the ten materials' 280 variants (45-50 s of compiling) shared it with the frame's own. They lost
  nothing either, with two worker threads or four; that is the path with four or more, where on a machine with as many
  cores the rest has threads of its own.
* Deferred, the first frame comes in half the time; the second then waits for the variants it needs among the rest
  (two cores), and the fourth arrives as before.
* Every variant compiled once (each compilation logged in a build for it): 280 with the rest deferred and with it at
  once, the same 10 versions, none twice.
* With the rest at the pool's low priority the waits at exit never ended on two threads (the tasks were not promoted
  out of the low-priority queue): they run at Godot's high priority.
* The shader cache after a run: the same 20 entries as before.

## Checks

* The image regression suite with the editor build and the release template, the setting on and the suite project's
  scene shaders removed from its cache first (every material compiled from GLSL, variant by variant, the rest deferred
  on two threads): 71 of 71 as their goldens (`gi_cover` within its known one level), the template's pictures as the
  editor's, 29 scene shader cache entries saved at exit.
* The suite's base group with four worker threads (the rest at once), scene shaders removed again: 42 of 42.

## Decision

KEEP, on: the same shaders and the same pictures, the first frame with uncached materials sooner.

## Rejected

* The rest of a group at low priority (above).
* The rest deferred to the next frame on every machine: with threads to spare, the rest started at once finishes
  sooner, and a variant asked for is more often done when it is; a frame waiting for its variants one at a time (the
  version's lock held while each compiles) would be slower than stock there.
* Each variant compiled only when asked for and never in the background: a pass first used late (a reflection probe, a
  light switched on) would compile on the render thread then.

## On the RTX (milestone 354)

The baked showcase (milestone 343's export) run by the release template, every start cold (a new APPDATA and NVIDIA
driver cache folder), decision 0500's skip on, the first frame from loading the rooftops (jobs m354b, m354c, m354e):

| | the first frame |
|---|---|
| off | 24.71, 42.90, 43.27 (sampler), 43.37, 43.33 s |
| on | 43.04, 42.60, 43.20 (sampler), 42.48, 42.40 s |

* 1327 shader variants compiled either way: with 24 worker threads every group's tasks start at once and compile the
  rest; the setting changes only which thread compiles a group's first variants. 0.1-0.9 s sooner on (1-2 %), within
  the runs' spread. (The first run after the build, 24.7 s, was as fast as m343d's 23.7 s: a cooler laptop.)
* Without the skip, one run each: 147.5 s on, 136.9 s off (stock's first frame waits for the pipelines; m343: 93-131 s).
* Why so little, with the hitch sampler (job m354c, the setting on): 44 % of the first frame's 33.7 s step is the render
  thread in `version_is_valid()` → `_compile_version_end()` → `_compile_variant()`, under `_render_sdfgi()`. The people's
  materials' shaders were valid with the base group when SDFGI's first draw enabled the advanced group; this decision's
  path is for versions not yet valid, so a valid version ended the new group as stock does, compiling its unstarted
  variants on the render thread.
* Not waiting for such a group (job m354e, a wip build): the render thread then compiled the same variants for the
  pipelines' vertex input masks (`_mesh_generate_all_pipelines_for_surface_cache()` → `fellow_version_get_vertex_input_mask()`
  → `_fellow_compile_variant_only()`, 32 % of a 32.4 s step), the pipelines of every pass made for each new surface at
  its first frame: first frames 42.40 (sampler), 42.93, 42.25 s against 43.20, 42.35 s — nothing. Not kept.

KEEP stays: nothing lost, a little gained. The showcase's first frame is the pipelines made for every pass of each new
surface at once, their variants compiled to read their vertex input masks.

## Next

* The pipelines of passes a surface's first frame does not draw (the SDF and GI passes' for a surface out of SDFGI's
  cascades, the motion pass's for a static one) made later, or their masks from the shader's reflection without its
  variant compiled.

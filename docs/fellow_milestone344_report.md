# FellowEngine — milestone 344 report (a material's shader compiled as it is asked for)

Status: **FINAL** (2026-12-08). Branch `fellow/geometry`. Decision 0501 (on). lavapipe in the cloud container
(2 vCPUs); no GPU (the RTX laptop not used in this milestone).

## What

Milestone 343's next step: the first frame's own seconds once draws no longer wait for their pipelines were the render
thread compiling, from GLSL, the shaders of materials the shader cache does not have — on the RTX the showcase's people,
whose materials are made at run time and which the export's shader baker cannot see. Godot compiles every variant of a
material's shader (28 in Świetliki: 8 in Forward+'s base group, 20 in the advanced one SDFGI enables) and the
first thread to ask for it waits for all of them; a frame draws with a few.

`rendering/fellow/frame/lazy_shader_compile` (on): each variant is compiled when it is first asked for, by the thread
asking, and a shader is valid once each group's first variant is. The rest compile on the worker threads — launched at
once with four threads or more, at the next frame's start with fewer (then the frame setting the material up compiles
only what it draws with) — and a group is saved to the shader cache when its last variant is done, as before.

## Measured

Świetliki on lavapipe (two worker threads), its materials' shaders removed from the shader cache before each run,
`first_frames.gd`:

| | the first frame | the 4th |
|---|---|---|
| as before | 24.9, 25.0, 26.7, 26.6, 30.2 s | 35.1, 35.1, 37.2, 39.0, 41.7 s |
| compiled when asked for, the rest at once | 24.3, 25.0 s | 34.4, 35.1 s |
| **the rest after the frame** | **13.0, 12.7, 15.1, 13.2 s** | 33.1, 30.6, 39.4, 34.9 s |
| four worker threads on the two cores: as before; the setting (the rest at once) | 25.4, 26.1; 26.0, 25.5 s | 35.7, 37.3; 35.8, 35.9 s |

* On two cores the rest of a group compiled at once shares the processor with the frame's own variants: nothing
  gained, nothing lost, with two worker threads or four. Deferred to the next frame, the first frame comes in half the
  time; the second then waits for its variants among the rest, and the fourth arrives as before.
* The same 280 variants compiled either way (10 materials × 28), none twice.
* The rest at the pool's low priority left the waits at exit unanswered on two threads: high priority, as Godot's.
* With four threads or more the rest starts at once: a frame waiting for its variants one at a time behind the
  version's lock would be slower than stock where threads are spare. Not measured on a machine with many cores yet.

## Checks

* The image regression suite with the editor build and the release template, the setting on and the suite project's
  scene shaders removed from its cache (every material compiled from GLSL, variant by variant, the rest deferred): 71
  of 71 as their goldens (`gi_cover` within its known one level), the template's pictures as the editor's.
* Its base group with four worker threads (the rest at once), the scene shaders removed again: 42 of 42.

## Next

1. The RTX: the showcase's first start with and without the setting (decision 0500 on and off), a pool of 24 threads.
2. A loading screen showing the counts while the frames answer (decision 0500): in the showcase and in the prototyping
   kit.
3. The Mobile renderer; a prototype shared as a link (a web export, which needs a container with Emscripten).

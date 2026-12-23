# 0627 — materials with a plain light while their lit shaders compile

Status: **KEEP** (part of `rendering/fellow/frame/skip_uncompiled_stand_in`; acts only with
`frame/skip_uncompiled_draws`, which is off) · Branch `fellow/geometry` · Code:
`forward_clustered/scene_shader_forward_clustered.{h,cpp}`, `forward_clustered/render_forward_clustered.cpp`,
`shaders/forward_clustered/scene_forward_clustered.glsl`, `renderer_rd/pipeline_hash_map_rd.h` · Check: pictures of the
exported showcase's first seconds on the RTX (jobs m471a, m471d, m471f); the regression suite.

## Problem

Decision 0626 shows a cold start's scene in grey from its second frame, but its colours come 15 to 40 s later, and
what the grey stand-in cannot draw (terrains, alpha-cut leaves) stays missing until then. A material's own code is not
what takes the driver so long. The lighting is: every light type, shadow, reflection and GI path the lit ubershader
holds. The grey stand-in, without them, compiled in 0.6-0.9 s instead of 13-15.

## Change

* **A plain variant of every material's shader.** Four more variants of the scene shader (a group of its own, with and
  without separate specular and motion vectors): the material's own vertex and fragment code, textures and emission
  with the stand-in's light, the environment's ambient and the directional lights without shadows. No decals either.
* **Drawn while the lit pipeline is missing**, before the grey stand-in is considered. It moves its vertices and cuts
  its alpha as the material does, so terrains and leaves are drawn too, transparent surfaces as well.
* **Compiled first.** As a scene's surfaces are set up, each one's plain pipeline and its depth pre-pass's go to the
  worker threads at high priority; the queued lit ones (decision 0500) wait for them.
* The group is compiled, and baked by an export's shader baker, only when `skip_uncompiled_draws` is on.
* `RenderingServer.fellow_get_stats()` counts `pipeline_plain_draws`.

## Measurements

The exported showcase, cold starts, RTX 5070 Ti Laptop, 1920x1080, pictures at set times after the first frame (jobs
m471a, m471d, m471f):

| after the first frame | decision 0626 (grey) | with the plain light |
|---|---|---|
| 4 s, the rooftops | the square in grey | walls, paving and roofs with their textures; the people grey |
| 10 s, the rooftops | the square in grey | whole, the people in colour; no shadows, the fountain without water |
| 0.5 s, the valley | houses in grey, no ground | ground, houses, player and fire in colour |
| 8 s, the valley | as above | as above; no grass or trees |

* Everything compiled after 73.6 s in the one start followed to its end (job m471a); 113-119 s in milestone 470's.
* The lit materials, and shadows with them, come between 14 and 40 s.

## What it does not do

* The first picture of the rooftops is white: the automatic exposure has not settled on the scene yet.
* The valley's grass and trees come only after about 15 s, their pipelines compiled or not. Likely (read in
  the code, not measured): their cells are placed by low-priority tasks, which wait behind the compiling ones.

The regression suite with the release template, on a build with decisions 0626 to 0628: 339 of 340 scenes identical;
`gi_cover` 1 level off on 0.08 % of its pixels in one of its two builds, SDFGI's known variation.

## Decision

Keep, with the stand-in: the plain light shows the materials, the stand-in what the plain shaders have not compiled
for yet. Off with it, and with `skip_uncompiled_draws` off (the default) nothing changes and nothing more is compiled.

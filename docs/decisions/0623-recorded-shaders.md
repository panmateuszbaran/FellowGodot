# 0623 — recorded shaders for the shader baker

Status: **KEEP** (`rendering/fellow/pipelines/record`, off, as before; what it records is baked by the next export) ·
Branch `fellow/geometry` · Code: `servers/rendering/renderer_rd/fellow_shader_record.{h,cpp}`,
`renderer_rd/storage_rd/material_storage.cpp`, `editor/export/shader_baker_export_plugin.{h,cpp}`,
`renderer_rd/forward_clustered/scene_shader_forward_clustered.{h,cpp}` (the replay's fix) · Check: the exported
showcase's first starts on the RTX (jobs m468a-m468f); a small project on lavapipe.

## Problem

Godot's shader baker compiles, at export, the shaders of the materials the export holds. Decision 0609 added a script
hook for materials made at run time. Its worth on the RTX had not been measured, and it covers only what its author
thought of: with it, the showcase's first start still compiled 160 shader variants, without it 370.

**The hook measured** (job m468c, five cold starts each, decision 0500's option on): the first frame at a median of
13.6 s with the hook, 15.3 s without. With the option off, where the first frame waits for every pipeline in view, no
difference shows (three each: 99-129 s with, 95-134 s without).

## Change

* **Recording.** While `pipelines/record` is on (decision 0171), the run also records the code of every shader set that
  the export has not baked, whoever makes it: a script, a node, an add-on. The codes go into a second file beside the
  pipelines' (`fellow_pipelines_shaders.json`), merged with what is there.
* **Baking.** An export with the shader baker on reads that file, makes the shaders and bakes them with the others.
* **Two faults in the replay of recorded pipelines (decision 0171), found here.**
  * *Pipelines that never came.* Some shader variants belong to groups that are enabled when a frame first needs them
    (motion vectors, separate specular, virtual shadow maps). Until then the variant is an empty placeholder. For
    materials made before that frame the replay asked for their pipelines anyway: each failed with an error and was
    then never compiled again, so a draw that waited for it drew nothing. Those entries now wait, and are replayed
    when the group is enabled.
  * *All at once.* The replay queued every recorded pipeline at low priority. A draw in the first frame that needed one
    waited behind hundreds that only a later weather or light needs. They are now held and submitted a few at a time
    (decision 0500's queue): a draw that asks for one still held has it compiled at high priority.

## Measurements

The showcase was recorded once from its start on the rooftops until nothing compiled: 51 shaders (280 KB) and 492
pipelines. Cold starts of its export on the RTX 5070 Ti Laptop at 1920x1080, the seconds to the first frame, medians
(with decision 0500's `skip_uncompiled_draws` on, five each; off, as is the default, three each). The laptop changes
between a fast and a slow state from run to run, so only the columns of one job compare:

| | variants compiled in the game | option on | option off |
|---|---:|---:|---:|
| nothing recorded (job m468d2) | 160 | 17.5 s | 100.6 s |
| **the recorded shaders** | **9** | **15.2 s** | **94.4 s** |
| nothing recorded (job m468f) | 160 | 14.6 s | 107.1 s |
| the shaders and the pipelines, held | 9 | 14.7 s | 100.2 s |

* What the nine remaining variants are was not looked into.
* Baking the shaders saves about 2 s of a first frame, not more: most of it is the driver compiling pipelines and the
  render thread making the effects' (decision 0624).
* The replayed pipelines neither help nor harm a first frame now; they are for what a play-through meets later (decision
  0171's measurement). Before the fixes, with the option off: 49.5-55.0 s, a false gain (218 pipelines failed and
  their draws were missing); with the first fix alone 180.2-184.5 s against 98-102 without the file.
* Before the first fix a start on the RTX logged 25 failed pipelines with the option on, 218 with it off; after, none.
* The package grows from 462.9 to 468.5 MB. The export with the recorded shaders took 29 s, its resources converted by
  the export before it (47 s).

A project whose 24 materials, sky and particle shaders are all made in a script, on lavapipe: 207 variants compiled
in the game before, none after. Its first four frames took 26.6-31.0 s before, 5.3-6.3 s after (four runs each; one
of those after took 25.6 s, not explained).

The first fix, a smaller project with TAA on lavapipe: 66 pipelines replayed with 20 errors before, 87 with none after.

The regression suite with the release template: 339 of 340 scenes identical; `gi_cover` 1 level off on 0.08 % of its
pixels, SDFGI's known variation. Its second half ran on a build that also had decision 0624's change. It replays no
recorded pipelines.

## Decision

Keep. A game that ships with the baker should be played once with `pipelines/record` on, then exported.
The option is documented in `docs/FELLOWENGINE_OPTIONS.md`.

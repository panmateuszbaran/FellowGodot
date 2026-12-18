# FellowEngine — milestone 464 report (the baked people's first start on the RTX, interrupted)

Status: **FINAL, incomplete** (2026-12-18). Branch `fellow/geometry`. No decision (a measurement, no change). The RTX
5070 Ti laptop, jobs m464a and m464b: milestone 460's editor and release template (one commit), wt-fellow at
a071acdb9b. The owner asked to stop using the GPU during m464b; it was aborted and the job queue paused.

## Question

Milestone 451 (decision 0609) bakes the materials the showcase's people are dressed in at run time into an export, a
shader-baker hook. On lavapipe it left no shader to compile for them at a first start. Milestone 343 had put those
shaders at 65 % of the exported showcase's 20-40 s first frame on the RTX, with decision 0500's option to leave out
draws whose pipelines are not ready (off in the showcase). Left to measure: the RTX's first start with the hook.

## Measured

The showcase exported with Godot's shader baker (1080p, a new APPDATA and a new NVIDIA driver cache each run, the
showcase's own settings, `first_frames.gd` as job m343b):

| export | shader baking steps | first frame (the picture complete) |
|---|---:|---:|
| with the hook (m464a, a fresh export folder) | 1 882 | 96.1 s, 97.8 s |
| without the hook, a fresh export folder (m464b) | 1 672 | not run: stopped |
| milestone 343's baked export, no hook (job m343b) | — | 95.4, 102.6, 93.3, 130.7 s |

With the hook, the runs compiled 2 shaders from GLSL; the rest came baked. The frames waited for pipelines 44 times,
85 s in all, out of 592 compiled in the background and 85 at once. The first frame is spent there, on the surfaces'
pipelines (milestone 343's finding), not on the people's shaders.

**Found: a stock export carries every shader it ever baked.** Job m464a's second export, without the hook, baked 883
steps and still held the people's shaders. Godot's shader baker keeps a list of what it baked in the export folder
(`.godot/exported/<hash>/shader_baker/<platform>/<driver>/file_cache`). Each export adds every shader on that list,
even ones no resource of this export uses. Its first starts (105.8, 106.4 s) are not a comparison. For a game, the
same behaviour means stale shaders kept in later exports until the folder is cleared. The m464a cache folder was set
aside (renamed `890264948_m464a_hook`) for the clean export.

## Verdict

With the showcase's settings, the hook does not shorten the first frame on the RTX: it stays about 96 s, as milestone
343's. The hook's gain would show with decision 0500's option on, where the people's shaders were most of the first
frame. That, and the clean export without the hook, remain to be run when the GPU is allowed again.

## Next

* On the RTX: the clean export without the hook against the one with it, the option off and on.
* The baker's stale shaders: an export option to rebuild the list (the folder cleared) before a release export.

# FellowEngine — milestone 336 report (a player's first run)

Status: **FINAL** (2026-12-07). Branch `fellow/geometry`. Decisions 0491 (rejected), 0492 (rejected), 0493 (measured;
the hitch sampler's change kept). On the RTX through the night (jobs m336b-m336k), the checks on lavapipe.

Every frame-pacing measurement of milestones 333-335 ran with warm caches, or with a new user folder while the GPU
driver's own cache of compiled pipelines stayed warm. This milestone measured what a player sees the first time:

* **The showcase exported** (job m336b), with Godot's shader baker and without, from FellowEngine's Windows editor
  with milestone 335's release template: the baked pack 453 MB, the plain 398 MB.
* **A new user folder** (Godot's shader and pipeline caches empty), the driver's cache warm: the baked export's first
  frame after 2.4-2.9 s, the plain export's after 7.8 s — the baker saves what it should (milestone 334's 17 s was a
  run from the project folder).
* **A driver that never saw the game**: `__GL_SHADER_DISK_CACHE_PATH` pointed at a new folder moves NVIDIA's Vulkan
  pipeline cache on Windows (`LOCALAPPDATA` does not). The baked export's first frame then comes after **85-94 s**
  (ten runs), and the main thread, drawing it, answers none of the window's messages meanwhile. That is every
  player's first start, and every start after a driver update or a change to the engine's shaders.
* **Where the minute and a half goes** (FellowEngine's statistics, the hitch sampler): 668 pipeline compilations of
  about 3.2 s each on the worker threads (2157 s of their time over 24 threads), 99 on the render thread, 1623 shader
  variants made; the render thread waits 56-76 s in the draw lists for the first frame's ubershader pipelines, which
  Godot asked for, with every surface's, as the scene loaded.

## Tried

| decision | what | result |
|---|---|---|
| 0491 | the gas's 34 compute pipelines on the worker threads at once (the sampler had put 91 % of the frame there) | 1.5 → 0.45 s of a 90 s frame: rejected |
| 0492 | the compilations a frame waits for moved ahead of the queue, a list looked through for its missing ubershaders first | the first frame 89 → 83-86 s, the frames after it worse: rejected |
| — | draws waiting for their specialized pipelines instead of the ubershaders (`debug/wait_pipelines`) | 125-134 s: worse |

The ubershaders the first frame needs take most of the minute to compile even at the front of the queue. An
experiment build (not kept, jobs m336l-m336p) went the other way: the draws whose ubershader is not compiled skipped,
not waited for — the first frame still 78 s, because a 2D pipeline of milliseconds and the shader variants waited
behind the scene's 600 compilations (the sampler) — then with the surfaces' ubershaders asked for at low priority and
the waited-for compilations ahead of the queue: **the first frame 26 s**, the scene filled in by about 46 s (drawn with
the ubershaders meanwhile, 40 ms frames), against 85-103 s of one frame. That is the next milestone's design; the
experiment's code is the RTX laptop's job bundle `.tools/bundles/m336o.bundle` (branch `wip/m336g`, not pushed).

## Kept

* **The hitch sampler over long steps** (decision 0493): it had kept a step's first 256 samples (its first quarter
  second) while reporting them as spanning the step, and described the 90 s frame by the gas's set-up in its first
  0.26 s — decision 0491's wrong turn. Past 256 samples every other one is now dropped and the interval doubled.

## The night's work in one comparison (job m336r)

The branch as this milestone leaves it, the rooftops' demo at 1080p on the RTX with warm caches, the whole demo twice
each, alternating: the showcase's settings ("now") against the options of milestones 333-335 set back with an
`override.cfg` ("before": SDFGI's cut spread off, autotune on, lazy variants' masks off, autotune's prepared pipelines
at high priority, no dynamic buffer reserve; decision 0486, the warm-up's view size, has no setting and stays):

| | before | now |
|---|---|---|
| the first frame | 1.28, 1.32 s | 0.52, 0.79 s |
| the longest frame | 121, 176 ms | 26.4, 25.5 ms |
| p99.9; p99 | 31.9, 29.9; 16.5, 17.0 ms | 23.7, 21.5; 17.2, 15.3 ms |
| frames over 25 ms; over 33.3 ms | 13, 14; 6, 5 | 3, 1; 0, 0 |
| pipelines compiled during the demo | 195, 222 | 18, 17 |
| median frame; median GPU | 9.99, 10.02; 8.71, 8.61 ms | 10.35, 9.77; 8.97, 8.06 ms |


* RTX (an RTX 5070 Ti Laptop GPU): jobs m336b (the exports and their first runs), m336c-m336d (which caches a run
  starts with), m336e-m336i (the sampler, the statistics, decision 0491), m336j-m336k (decision 0492, the specialized
  pipelines), m336l-m336p (the experiment: draws that skip, the speculative compilations at low priority).
* The image regression suite with the release template (the sampler's change; the rejected changes reverted): 71 of 71
  as their goldens (`gi_cover` within its known one level).

## Next

1. A first start that answers (from the experiment above): draws that do not wait for their ubershaders, the
   speculative compilations at low priority, the short ones (2D pipelines, shader variants, what a frame needs) ahead
   of them; a count of the compilations pending, for a loading screen; then the first frame's own 26 s (39 % of it the
   render thread making shader variants for the materials the baker missed).
2. Fewer pipelines before the first frame: which of the 668 the first frames draw with (Godot asks for every surface's
   ubershader in every pass it could be drawn in), and the 32 shaders the baker misses (31 scene shader versions
   compiled as the people load — the materials `fellow_person_*.gd` and the hair make at run time — and a particles
   shader; job m336b's verbose run).
3. From milestone 335: the first frame with warm caches (0.5-0.8 s), autotune in the showcase again, the shadow
   passes' instance data mapped once.

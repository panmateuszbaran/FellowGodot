# 0493 — A player's first run, measured: 2.4 s with the shader baker, 85-94 s on a GPU driver that never saw the game

Status: **MEASURED; KEEP** (diagnostics: the hitch sampler's samples over the whole of a long step) · Branch
`fellow/geometry` · Code: `servers/rendering/fellow_hitch_sampler.cpp` · Check: the exported showcase on the RTX (jobs
m336b-m336p)

## Problem

Milestone 334 measured a player's first run of the rooftops' demo from the project folder (a release template with
`--path`, the user folder new): its first frame after 17 s, Godot's shaders compiled from source, and supposed that an
export with Godot's shader baker would skip most of it. Nobody had exported the showcase, nor run it on a GPU driver
that had not compiled its pipelines before: NVIDIA's driver keeps its own cache of compiled pipelines, outside the
game's user folder, which every earlier "cold" run had warm.

## Method

* **Exports** (job m336b): FellowEngine's Windows editor exported the showcase with milestone 335's release template
  as its custom template, twice — the shader baker on (`shader_baker/enabled`, decision 0169's FellowEngine effects
  baked with it) and off — from an `export_presets.cfg` the job wrote and deleted (not committed: the showcase has no
  preset). The baked pack 453 MB, the plain one 398 MB; the baked export took 114 s, the plain 7 s. The baker printed
  six times `Index p_pass = 1..3 is out of bounds (draw_passes.size() = 1)` (stock: a `GPUParticles3D`'s draw passes
  read past their count); the export succeeded.
* **A new user folder**: `APPDATA` pointed at a new folder (Godot's shader cache and pipeline cache).
* **A driver that never saw the game** (job m336d): `__GL_SHADER_DISK_CACHE_PATH` pointed at a new folder moves
  NVIDIA's Vulkan pipeline cache on Windows too (187 MB after one run); `LOCALAPPDATA` does not move it, and
  `__GL_SHADER_DISK_CACHE=0` does not turn it off. Each "fresh driver" run below had a new folder of its own.
* The demo's first 300-700 frames with `showcase/tools/demo_perf.gd` (`--main-pack` for the later jobs), FellowEngine's
  statistics around the first shot (`--stats_dump`), the hitch sampler.

## Measurements

RTX (an RTX 5070 Ti Laptop GPU, 24 threads), the rooftops' demo at 1080p, the time from start to the first frame:

| | baked export | plain export |
|---|---|---|
| warm (both caches) | 0.37 s | 0.39 s |
| a new user folder, the driver's cache warm | 2.4-2.9 s (five runs) | 7.8, 7.9 s |
| a new user folder and a fresh driver cache | 84.8-94.0 s (ten runs, builds of milestones 335-336) | (not run) |

The baker does what it should: 5.4 s less in a first run where the driver knows the pipelines. A baked export still
compiled 32 shaders at its first start (materials the showcase's scripts make at run time). But on a machine whose
driver never compiled the game's pipelines — every player's first start, and every developer's after a shader change
— the first frame comes after a minute and a half, and meanwhile the main thread, drawing it, does not answer the
window's messages (Windows marks such a window as not responding after five seconds).

FellowEngine's statistics after that first frame (job m336h): the worker threads had compiled 668 pipelines in
2157 s of their time (3.2 s each; 24 threads, about 90 s), the render thread 99 more (6 s); 1623 shader variants made
(169 s of thread time); the render thread waited 76.4 s for 26 pipelines. The hitch sampler (job m336i, with this
decision's change) on the first frame: 97 % of the main thread in `RenderingServerDefault::draw()`, 54 % in the depth
pre-pass's draw list waiting for pipeline compilations — the ubershader pipelines Godot asks for, at high priority and
in the order the scene's surfaces were set up, for every surface as the scene loads, and the first frame's draws wait
for theirs. Tried against it: the gas's compute pipelines in parallel (decision 0491: 1 % of the frame; rejected), the
waited-for pipelines moved ahead of the queue (decision 0492: 3-7 %; rejected), the draws waiting for their
specialized pipelines instead of the ubershaders (`debug/wait_pipelines`: 125-134 s, worse).

## Experiments toward a first start that does not wait (not kept)

* **The 3D draws not waiting** (job m336l, an experiment build: `debug/skip_missing_ubershaders`, a draw whose
  ubershader is not compiled skipped and printed): the first frame still took 78.2 s (the same run without it:
  103.2 s, the laptop warmer); after it the scene filled in over 13 s (skipped draws: 8800 a frame at first, the last
  at 96 s), the frames between at a median of 10.4 ms. The render thread's pipeline waits in that first frame: one, of
  46 s; its waits for shader variants 24 s.
* **That one wait** (job m336m, the sampler): 54 % of the first frame in `RendererCanvasRenderRD::_render_batch()`
  waiting for a 2D (canvas) pipeline — a compilation of milliseconds, queued at high priority behind the scene's
  600 — and the waits for shader variants likewise behind them. Every short task the render thread needs waits behind
  the flood of multi-second pipeline compilations Godot queues at high priority as the scene loads.
* **The three together** (jobs m336o, m336p, an experiment build: the draws skipping, the surfaces' ubershaders asked
  for at low priority as the scene loads, decision 0492's expedited waits and look-ahead): the first frame **25.6,
  25.4 s**; its canvas wait 9.6 s, its waits for shader variants 10.0 s. The scene then filled in: fewer than 100
  draws skipped a frame from 41 s, fewer than 10 from 46 s, the last at 96 s — and meanwhile the frames drew with the
  ubershaders (the specialized pipelines queued behind the low-priority flood): a median of 40.7 ms over the first
  120 s, against about 10 ms once compiled. Ready to play after about 46 s instead of 85-103 s, the window answering
  after 26 s instead of 85-103 s — with a loading screen over the filling in, not without one.
* **What that first frame still waits for** (job m336o, the sampler; 28.8 s that run): 39 % in SDFGI's first region
  pass making shader variants on the render thread (`ShaderRD::_compile_variant()`: SPIR-V parsed and reflected) for
  the materials the baker did not see — the 32 shaders the showcase's scripts make at run time.

## Change

The hitch sampler kept the first 256 samples of a long step's stepping thread — its first quarter second — while
reporting the samples as spanning the whole step: jobs m336e and m336h described the 85-94 s first frame by its first
0.26 s (the gas being set up, which took 1.5 s of it) and sent decision 0491 the wrong way. When the samples fill, every
other one is now dropped and the interval between them doubled, so that they cover the whole step at any length (job
m336i: 153 samples over 91 s). Diagnostics; a step under a quarter second is sampled as before.

## Decision

KEEP the sampler's change; the rest is a measurement. The next milestones' first-start work, from the experiments: a
first start whose draws do not wait for their ubershaders, whose speculative compilations (every surface's ubershaders
asked for as the scene loads) run at low priority, and whose short compilations — 2D pipelines, shader variants,
the pipelines a frame needs — go ahead of them (job m336o: the first frame 85-103 → 26 s, ready after about 46 s);
with a count of the compilations pending, for a loading screen over the filling in; and next the first frame's own
26 s (its 2D pipeline and shader variant waits, the shaders the baker missed).

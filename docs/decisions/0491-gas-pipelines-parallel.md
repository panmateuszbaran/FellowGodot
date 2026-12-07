# 0491 — The gas's compute pipelines made in parallel: rejected, they were not what a fresh driver's first frame waits for

Status: **REJECTED** (no change kept) · Branch `fellow/geometry` · Code (reverted):
`renderer_rd/effects/fellow_gas.{h,cpp}`, `fellow_gas_burn.cpp` (`FellowGas::_fellow_make_pipelines()`),
`servers/rendering/fellow_settings.{h,cpp}` (`frame/parallel_effect_pipelines`) · Check: the exported showcase on the
RTX with a fresh GPU driver cache (jobs m336e, m336g)

## Problem

Milestone 336 measured a player's first run of the exported rooftops' demo (decision 0493 has the method): on a GPU
driver that never saw the game, its first frame took 85-94 s. The hitch sampler (job m336e) put 91 % of that frame's
main thread in `FellowGasVolume3D::_rt_configure()` — `FellowGas`'s 23 simulation and 5 rendering compute pipelines,
created one after the other on the render thread, inside NVIDIA's compiler.

## Change (tried)

`frame/parallel_effect_pipelines`: the gas's simulation, rendering and burning pipelines made on the worker threads at
once, the render thread waiting for the batch; `FELLOW_LOG_PIPELINES=1` printed each batch's time.

## Measurements

RTX, m336b's baked export of the showcase run with a release template of this change (`--main-pack`), each run with a
new user folder and a new driver cache folder (`__GL_SHADER_DISK_CACHE_PATH`), the demo's first 300 frames (job m336g):

| | parallel | serial (`--set` off) | parallel again |
|---|---|---|---|
| the first frame | 89.6 s | 89.7 s | (job m336h: 93.7, 94.0 s) |
| the gas's batches: rendering, simulation, burning | 123, 242, 84 ms | 333, 921, 274 ms | 159-176, 257-260, 114-120 ms |

The gas's 34 pipelines took 1.5 s one after the other on a fresh driver, 0.45 s in parallel — about 1 % of the
first frame either way. The hitch sampler kept a long step's first 256 samples only (its first quarter second, while
the gas was being set up); milestone 336 makes it thin its samples over the whole step, and the whole step is the draw
lists waiting for ubershader pipelines (decision 0492).

## Decision

REJECTED: no measurable change to the first frame. Reverted.

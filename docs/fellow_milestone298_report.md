# FellowEngine — milestone 298 report (the rain view's lost GPU found and fixed)

Status: **FINAL** (2026-12-02). Branch `fellow/geometry`. Decisions 0442-0446; decision 0436 closed. On the RTX 5070 Ti
laptop (about 450 runs of the brazier's storm view, 13 s each, and four minutes of frame timing; moderate GPU use as the
owner asked) and in the cloud (lavapipe).

* **What lost the GPU.** Decision 0436's Xid 13 (`SKEDCHECK36_DEPENDENCE_COUNTER_UNDERFLOW`, NVIDIA's compute work
  distributor) or hang, in about a third of the runs of the brazier's view in the storm with a sized omni light, comes
  from FellowGasVolume3D's simulation steps between the frames drawn: about 55 levels of the render graph in a row,
  nearly every one an indirect dispatch of the smoke's sparse bricks, most behind a barrier of image layouts alone. The
  graph's barriers are right by Vulkan's rules (a dumped graph replayed with them: no read left unseen); NVIDIA's driver
  wants more.
* **The fix — `rendering/fellow/frame/graph_indirect_barriers`** (decision 0446; Any Read by default): the barrier
  before every group with an indirect dispatch or draw takes any read in its destination. As is 8 of 20 runs lost or
  hung, the indirect read alone 1 of 8, any read 0 of 20 (jobs m299l, m299n). The frame's time
  unchanged within 1 % (GPU 10.16 → 10.18 ms a frame, job m299m).
* **How it was found — decision 0444's probe and dump.** The validation layer, built from source on the laptop
  (synchronization, core, GPU-assisted), found other things (below) but nothing here; NVIDIA's checkpoints before every
  command, full barriers, or the graph's commands in recorded order all hid it. `debug/graph_barrier_probe` then took
  full barriers apart: the barriers the graph emits with their destination access widened 0 of 8, their source access
  or stages 8 of 16, barriers where it emits none 6 of 16; in frames not drawn 0 of 16, in frames drawn 7 of 16; before
  groups with an indirect command 0 of 16. `debug/graph_dump` printed the frames with every command's resources and
  `benchmarks/tools/graph_dump_check.py` replayed their barriers.
* **Fixed on the way.** The present thread signalled a semaphore a presentation could still hold (decision 0442,
  `frame/present_image_semaphores`: the image's own semaphore, as stock presents; the validation layer's error gone).
  Stock SSIL declared its RGBA16F storage images 16-bit UNORM (decision 0443). Stock's graph dropped a resource's second
  usage in one list — the gas's brick mask, bound read-only and read-write in one compute list, was taken as only read
  (decision 0445, `frame/graph_merge_usages`: usages merged). None of the three was decision 0436's cause.

## Checks

* The regression suite on lavapipe, the editor build and the release template: 52 of 52 exact with the probe and the
  merge (twice) and with decision 0446 by default (below); the template's pictures the editor build's.
* The brazier's storm view on the RTX, the arms interleaved, a hung run killed after a minute: jobs m298a-c, m299a-n.
* The settings' class reference regenerated (`doc/tools/fellow_settings_docs.py`, 419 settings).

## Next

1. The sized chandelier back in the showcase (decision 0432 made it a point) once its other views run without loss.
2. SDFGI's remaining leaks in rooms (probes in walls and windows).
3. A depth attachment the graph loads in the frame after the one that wrote it without a barrier
   (`graph_dump_check.py`'s one finding), and the readbacks' write-after-write the validation layer saw.

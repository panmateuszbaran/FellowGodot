# 0436 — The brazier's rain view's lost GPU: a soft-shadowed omni light and the brazier's smoke drawn in the storm

Status: **FIXED in milestone 298 by decision 0446** (was OPEN: narrowed, not explained; see the last section) · Branch
`fellow/geometry` · Tool: `benchmarks/tools/repeat_runs.py` (new) · Check: `climb_look.gd --program=weather
--view=brazier --weather=4` drawing only its saved frames (`--every=300 --seconds=13 --skip=240`), on the RTX 5070 Ti
laptop at 1080p (driver's events from the Windows System log), jobs m293g-t, 193 runs

## Problem

Milestone 290 saw the GPU lost (a crash in `nvoglv64.dll` after `print_lost_device_info`) or the run hung in 5 of 20
runs of the brazier's view in the rain, always right after the first saved frame (4 s, the first frame drawn at all:
`climb_look.gd` draws only the frames it saves), with the brazier's old settings as with its new ones; the last eight
runs that night passed. Godot's breadcrumbs found every one of the frame's eight sent: the fault was in work they do
not mark.

## Diagnosis

**What the driver recorded.** At the minute of each lost run the System log has nvlddmkm's events: twice event 13,
`Graphics Exception: SKEDCHECK36_DEPENDENCE_COUNTER_UNDERFLOW failed` and `Graphics Exception: ESR 0x407020=0x100
0x407028=0x0 0x40702c=0x13309a 0x407030=0x7`, then event 153 (`Error occurred on GPUID: 100`, the reset). Xid 13 is a
graphics engine exception — a shader or a command the hardware refused — not a timeout. The crash's own stack, named
with the build's linker map: `command_queue_execute_and_present()` → `on_device_lost()` (where the driver's crash is,
reading device-lost information).

**What the lost runs had in common.** Every one of them ran the showcase between commits b9eb9bde1e and 67eb7376c1:
the osteria's chandelier light sized (`OmniLight3D.light_size` 0.84 m: soft omni shadows) — the same light whose size
had crashed the persistent instance data that night (decision 0432); the chandelier is behind the osteria's walls, out
of the brazier's view, but within the frame's lights. Since it is a point again none was lost in 54 runs: 8 that night,
36 now with the current build (m293i-l: the screen gather with and without its screen trace, the gas without its
sparse bricks or its batched steps) and 10 with the very build that had lost it (m290n, m293k).

**Narrowed.** The light sized again (`--chandelier_size=0.84`) in every run, one thing changed per arm, the arms
interleaved, a hung run killed after a minute (jobs m293l-t):

| the light sized, and | lost or hung / runs |
|---|---:|
| nothing else | **15 / 40** (2/3, 1/6, 4/8, 3/7, 0/4, 2/6, 3/6) |
| the persistent instance data off (`cpu/persistent_instances`) | 1 / 5 |
| the positional shadow cache off (`shadows/positional_cache`) | 2 / 5 |
| the positional shadows' max-mip off (`shadows/positional_max_mip`) | 3 / 5 |
| the shadow filters' batched taps off (`shadows/batched_taps`) | 1 / 4 |
| the stable scene bits off (`frame/stable_scene_bits`) | 2 / 4 |
| FellowEngine's renderer off (`rendering/fellow/enabled`) | **0 / 14** |
| the weather clear instead of the storm (`--weather=1`) | **0 / 14** |
| FellowEngine's fluids' rendering off (`rendering/fellow/fluid/enabled`: the rain, its wetting, the gas) | **0 / 7** |
| the ground's wetness and puddles 0 (`climb_look.gd --rain_set=`) | 1 / 4 |
| the rain's splashes off | 2 / 4 |
| one drop of rain (`max_drops` 1) | 1 / 4 |
| the clouds off (`post/clouds/enabled`) | 1 / 6 |
| the gas volumes' rendering off (`fluid/gas_rendering`: the brazier's and the chimneys' smoke and flames) | **0 / 6** |
| the brazier's gas volume hidden (`climb_look.gd --gas_set=Brazier:visible:false`) | **0 / 12** |
| the osteria fire's gas volume hidden (in the sized light's reach) | 1 / 12 |

Of the 93 runs with the light sized, the storm and the brazier's smoke drawn (whatever else was off), 30 were lost or
hung (32 %): none of 14 is a chance of about 1 in 230, none of 13 (the gas's rendering off, alone or with the fluids'
switch) of 1 in 160, none of 12 (the brazier's volume hidden) of 1 in 110; one of four to twelve is nothing. None of the
five features of FellowEngine's renderer on the light's path stops it alone, nor the rain's wetness, splashes or drops,
nor the clouds, nor the osteria fire's smoke (the volume in the sized light's reach); FellowEngine's renderer off, the
gas volumes' rendering off, the brazier's volume hidden, or the weather clear does. The clear weather changes more than
the rain — the sun, the clouds, the fog, and the brazier's smoke, which the rain thickens (decision 0431) — and the
stable scene bits keep the wetted materials' pipelines in both weathers (decision 0161). So: a soft-shadowed omni light
in the frame (out of view, behind walls) and the brazier's smoke drawn as the storm makes it. (On lavapipe the Khronos
validation layer ran the showcase out of the cloud's 7 GB before its first frame.)

## Decision

OPEN. The showcase keeps the chandelier a point (decision 0432), so nothing the showcase does loses the GPU; a sized
omni light in a frame with FellowEngine's gas volumes drawn is not safe on NVIDIA until this is found. Next: the
validation layer (core, synchronization, GPU-assisted) on the RTX itself with the light sized, or NVIDIA's Nsight
Aftermath to name the faulting shader; then the brazier's gas rendering's passes one at a time (its light volume, the
march and its composite, its shadow on the scene) with the soft-shadowed light in the frame, and the brazier's smoke as
the storm makes it without the storm.

## Afterwards (milestone 296)

On the RTX (job m296a) `showcase/tools/lost_gpu_repro.gd` (decision 0439's small scene of these ingredients) ran five
times at 1280 × 720, 600 frames, without a lost GPU: it does not reproduce the showcase's. The validation layer is not
installed on the laptop (no Vulkan SDK, no explicit layer registered), so the run meant to be under it checked nothing.
Still open: the showcase's brazier view under a validation layer on the RTX (one installed with the owner's consent,
or built into the FellowGodot folder), then Nsight Aftermath.


## Afterwards (milestones 297-298): the render graph's barriers

On the RTX, the brazier's view with the chandelier sized (`climb_look.gd --chandelier_size=0.84`), the arms interleaved,
a hung run killed after a minute:

* **The Khronos validation layer** (1.4.335, built from source into the laptop's `.tools\vvl`, nothing installed; job
  m297c2, two rounds of synchronization, core and GPU-assisted validation; no run lost under it): the present thread
  signalled a semaphore a presentation could still hold (decision 0442, fixed — not this: 4 of 10 runs hung with the
  fix, 4 of 10 hung or lost without, job m298a); SSIL's storage images declared UNORM (decision 0443); an intermittent
  write-after-write between two buffer copies on one unnamed buffer (by elimination a readback's staging block); no
  out-of-bounds access GPU-assisted validation could check.
* **NVIDIA's checkpoints before every command** (`debug/gpu_checkpoints`, job m298b): none lost in 18 runs (every frame
  drawn or not, the lists recorded in parallel or not).
* **The render graph serialized** (job m298c): as is 3 of 6 lost or hung; with `debug/graph_full_barriers` 0 of 6; with
  `debug/graph_reorder` off (the commands in their recorded order, each with its own barrier) 0 of 6.
* **Which part of the full barriers, where** (decision 0444's probe and dump, jobs m299a-k, about 330 runs): the
  barriers the graph emits with any read in their destination access (0 of 24 with the access widened, 0 of 8 with only
  the destination's; the stages widened 4 of 8, barriers where the graph emits none 6 of 16, the source access 4 of 8);
  in the frames not drawn only (0 of 16; in the frames drawn 7 of 16), whose groups are the gas's steps — about 55
  levels of the sparse bricks' indirect dispatches in a row — and before the groups with an indirect command only
  (0 of 16). A dumped graph replayed with Vulkan's rules (`graph_dump_check.py --stages`) has no read its barriers do
  not make visible: the driver wants more than Vulkan asks.
* **The fix** (decision 0446, `frame/graph_indirect_barriers`, Any Read by default): any read in the destination of the
  barrier before every group with an indirect command. Jobs m299l and m299n: as is 8 of 20, the indirect read alone 1 of
  8, any read **0 of 20**; the frame's time unchanged within 1 % (job m299m). A resource's two usages in one list merged
  (decision 0445, the brazier's brick mask) did not matter. With the sparse bricks off 1 of 16 (as is 5 of 16): the
  indirect dispatches are most of it, not all.

**Status since milestone 298: FIXED by decision 0446** (a workaround for NVIDIA's driver). The showcase keeps the
chandelier a point (decision 0432) until the sized light has been run without loss in its other views.

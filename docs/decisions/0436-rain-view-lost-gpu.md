# 0436 — The brazier's rain view's lost GPU: a soft-shadowed omni light, the rain and FellowEngine's renderer

Status: **OPEN** (narrowed, not explained; no engine change — the showcase's lights are points) · Branch
`fellow/geometry` · Tool: `benchmarks/tools/repeat_runs.py` (new) · Check: `climb_look.gd --program=weather
--view=brazier --weather=4` drawing only its saved frames (`--every=300 --seconds=13 --skip=240`), on the RTX 5070 Ti
laptop at 1080p (driver's events from the Windows System log), jobs m293g-p, 128 runs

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
interleaved, a hung run killed after a minute (jobs m293l-p):

| the light sized, and | lost or hung / runs |
|---|---:|
| nothing else | **10 / 24** (2/3, 1/6, 4/8, 3/7) |
| the persistent instance data off (`cpu/persistent_instances`) | 1 / 5 |
| the positional shadow cache off (`shadows/positional_cache`) | 2 / 5 |
| the positional shadows' max-mip off (`shadows/positional_max_mip`) | 3 / 5 |
| the shadow filters' batched taps off (`shadows/batched_taps`) | 1 / 4 |
| the stable scene bits off (`frame/stable_scene_bits`) | 2 / 4 |
| FellowEngine's renderer off (`rendering/fellow/enabled`) | **0 / 14** |
| the weather clear instead of rain (`--weather=1`) | **0 / 14** |
| FellowEngine's fluids' rendering off (`rendering/fellow/fluid/enabled`: the rain, its wetting, the gas) | **0 / 7** |

With 42 % of the runs lost or hung as it is, none of 14 is a chance of about 1 in 1 900, none of 7 of 1 in 40; one of
five is not. None of the five features of FellowEngine's renderer on the light's path stops it alone; FellowEngine's
renderer off, its fluids' rendering off, or the rain away does. The stable scene bits keep the wetted materials'
pipelines in both the rain and the clear weather (decision 0161: a node that can wet the scene exists), so what the
rain adds is its data and its work — the wet surfaces' code running, the drops, their splashes and ripples, the shelter
heightfield — not other pipelines. (On lavapipe the Khronos
validation layer ran the showcase out of the cloud's 7 GB before its first frame.)

## Decision

OPEN. The showcase keeps the chandelier a point (decision 0432), so nothing the showcase does loses the GPU; a sized
omni light in a scene with FellowEngine's rain is not safe on NVIDIA until this is found. Next: the validation layer
(core, synchronization, GPU-assisted) on the RTX itself with the light sized, or NVIDIA's Nsight Aftermath to name the
faulting shader; then FellowEngine's rain work one part at a time (the wet surfaces' shading, the drops, their splashes
and ripples, the shelter heightfield's render, the rain's smoke on the brazier) against the soft shadow's.

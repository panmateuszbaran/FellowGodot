# FellowEngine — milestone 354 report (on the RTX: the reference switch's hitch found and gone)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0511 (on). The RTX 5070 Ti laptop (jobs m354b-m354f;
m354a stopped at the checkout: the laptop's work tree had `showcase/project.godot` as job m343b's export re-saved it,
now in a stash); lavapipe in the cloud container.

## What

Milestones 344-353 left three things for the RTX: decision 0501 (shaders compiled variant by variant on a cache miss)
and decision 0507 (a frame's shadow cycles in one mapping of the instance buffer), each measured only on lavapipe, and
decisions 0509-0510's character courses on a real CPU.

**Decision 0507 did not do what it was for.** The rooftops' demo with the showcase's reserve: no difference. Without
decision 0490's reserve the reference camera's switch was as before — 121-176 ms, sixteen new buffers of the secondary
list's ring in its frame, with 0507 on or off. Milestone 335 had taken those buffers for the shadow caches rebuilt at
the cut. A diagnostic build (job m354d, each new mapping of the list logged with the pass that asked) found the
showcase's particle colliders' heightfields instead: sixteen of them, all updated at the cut, each starting the list
again and taking a new buffer of the ring.

**Decision 0511** (`cpu/shared_pass_instance_buffer`, on): the heightfields' passes and SDFGI's regions go on after the
frame's earlier secondary passes in the list and its mapping, as 0507's shadow cycles do; Forward+ and Mobile.

**Decision 0501 on the RTX** gave 1-2 % of the baked showcase's 42-43 s cold first frame (with decision 0500's skip). The
hitch sampler showed why: the people's materials were valid before SDFGI's first draw enabled the advanced shader group,
and a valid version ended the new group on the render thread as stock does. Not waiting for it (a wip build) moved the
same compiles to the pipelines' vertex input masks: nothing gained, not kept.

## Measured

| | before | after |
|---|---|---|
| the reference switch without the reserve (job m354e) | 152.8, 148.5 ms; the ring 27 buffers | **27.3, 26.7 ms; 1 buffer** |
| the whole demo with the reserve: GPU median, wall p99 | 9.56, 9.57; 18.11, 17.97 ms | 9.14, 9.25; 17.45, 17.70 ms |
| with 0511, the reserve 512 against 0 (job m354f): the worst frame | 28.5, 29.3 ms | 29.7, 29.9 ms (no frame over 30 ms; 480 MiB less) |
| lavapipe, `heightfields.gd` (16 heightfields, 4 cube shadows, SDFGI) | 21 buffers (Mobile 17) | 1 (1), the same pictures |
| the baked showcase's cold first frame, decision 0501 off / on | 24.7, 42.9, 43.3, 43.4, 43.3 s | 43.0, 42.6, 43.2, 42.5, 42.4 s |
| Lights Lab at 1080p, decision 0507 off / on | 2.677 ± 0.063 ms | 2.655 ± 0.035 ms |

So the showcase no longer sets `frame/dynamic_buffer_reserve_mb` (512 → 0, stock). Decisions 0509-0510's courses on
the laptop's CPU with the Windows release template gave the same results as the Linux editor build, lane for lane;
`move_and_slide()` 5-7 µs alone (Jolt), 13-14 µs (GodotPhysics3D).

## Checks

* The image regression suite with the editor build and the release template (0511 on): 71 of 71 as their goldens (`gi_cover` within its known one level), the template's pictures as the editor's (`gi_cover`'s one level in one group).
* clang-format; the class reference (`xmllint`, `make_rst.py --dry-run`); the settings' descriptions regenerated.

## Next

1. The showcase's cold first frame (42 s with the skip): the pipelines of every pass made for each new surface at its
   first frame, their variants compiled to read their vertex input masks — the passes it does not draw yet made later.
2. The kit's arena with a boulder and a crowd (decisions 0509, 0510 in a game).

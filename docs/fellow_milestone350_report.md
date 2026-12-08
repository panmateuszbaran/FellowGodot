# FellowEngine — milestone 350 report (a frame's shadows in one instance buffer)

Status: **FINAL** (2026-12-08). Branch `fellow/geometry`. Decision 0507 (on). lavapipe in the cloud container
(2 vCPUs); no GPU.

## What

Back to the engine, the item milestone 335 left: the showcase's camera switch had grown Godot's ring of mapped
instance buffers for shadows from 4 buffers of 11 MiB to 20, and the new device memory held a frame up (decision 0490
then made memory ahead of time, an option). The cause: each omni light with cube shadows is a shadow cycle of its own,
and each cycle mapped the secondary list's instance buffer anew from element 0 — which takes the ring's next buffer,
the earlier cycles' draws reading the one before, and keeps it for the rest of the run. A frame drawing N cube
shadows grew the ring to N + 1 buffers: every first frame, every cut, any frame where many omni lights move.

`rendering/fellow/cpu/shared_shadow_instance_buffer` (on; Forward+ and Mobile): a cycle following another of the same
frame — nothing else having used the list in between — goes on after its elements in the same mapping. The draws read
the same data at other indices.

## Measured

Sixteen omni lights with cube shadows and a sun, every shadow drawn in the first frame and again after the lights move
(lavapipe, 640 × 360):

| | ring buffers made | buffer memory |
|---|---|---|
| Forward+: as before → one mapping | 17 → **1** | 20.2 → **9.2 MB** |
| Forward+, ten times the boxes (the buffer grows in the frame) | 34 → **3** | 34.3 → **13.7 MB** |
| Mobile: as before → one mapping | 17 → **1** | 18.2 → **4.2 MB** |
| Mobile, ten times the boxes | 34 → **3** | 35.0 → **8.7 MB** |

The pictures of every run identical with and without, pixel for pixel.

## Checks

* The image regression suite with the editor build and the release template: 71 of 71 as their goldens (`gi_cover`
  within its known one level), the template's pictures as the editor's.
* `git clang-format` clean; the class reference without warnings.

## Next

1. The RTX: the showcase's camera switch with the setting — the ring, the memory, whether decision 0490's reserve can
   be smaller.
2. Other per-pass buffers that grow with a frame's peak (the scene data's uniform buffers per shadow pass).

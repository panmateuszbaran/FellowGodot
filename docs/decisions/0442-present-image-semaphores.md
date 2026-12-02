# 0442 — The present thread presents on its image's own semaphore

Status: **KEEP** (`rendering/fellow/frame/present_image_semaphores`, on; false only as a diagnostic) — a real misuse
fixed, **not** decision 0436's cause · Branch `fellow/geometry` · Code:
`drivers/vulkan/rendering_device_driver_vulkan.cpp` (`fellow_command_queue_present()`),
`servers/rendering/fellow_settings.*` · Tools: the Khronos validation layer 1.4.335 built from source into the laptop's
`.tools\vvl` (job m297b2: nothing installed or registered, found through `VK_ADD_LAYER_PATH`),
`.tools\scripts\m297_rain_validate.py` · Check: decision 0436's view (the brazier in the storm, the osteria's chandelier
sized: `climb_look.gd --chandelier_size=0.84`) on the RTX 5070 Ti laptop at 1080p, jobs m297a, m297c2, m298a

## Problem

Decision 0436: with a soft-shadowed omni light in the frame and the brazier's smoke drawn in the storm, the GPU was lost
(nvlddmkm's Xid 13, `SKEDCHECK36_DEPENDENCE_COUNTER_UNDERFLOW`) or the run hung in about a third of the runs, always at
the first frame drawn after seconds of none (`climb_look.gd` draws only the frames it saves); never with FellowEngine's
renderer off. With the current build (job m297a): 2 of 6 runs hung there.

## What the validation layer found

Synchronization, core and GPU-assisted validation, two rounds of each, the chandelier sized and a point (job m297c2; no
run lost under the layer, whose pace changes the timing):

* **`VUID-vkQueueSubmit-pSignalSemaphores-00067`**, in every run, at the first drawn frame (4 s) and once more about 6 s
  later: a submission signals a semaphore "still in use by the swap chain" — the semaphore the last presentation of
  another image waited on, which the presentation engine holds until that image is acquired again.
* A write-after-write between two buffer copies in two command buffers on one queue (one unnamed buffer, in both arms:
  decision 0442's measurements below).
* Core: stock SSIL's storage images declared 16-bit UNORM for RGBA16F textures (decision 0443).
* GPU-assisted validation: no out-of-bounds access in the commands it could check (it stops after 8192 draws and
  dispatches per command buffer).

**Why.** FellowEngine's present thread (`frame/present_thread`, milestone 117) presents with the frame's own semaphore
as its wait — the one the frame slot's submission signals. Stock presents in the same call as the frame's last
submission, which also signals the image's own semaphore (`present_semaphores[image_index]`), and waits on that. A
presentation holds its wait semaphore until its image comes back from `vkAcquireNextImageKHR`; the frame slot's
semaphore comes back sooner — the slot's next submission signals it while it may still be pending: a binary semaphore
signalled with a wait pending is undefined behaviour, and a hardware dependency counter's underflow is what it looks
like — and the suspicion was that it needs a heavy frame after light ones (the presentation queue behind, the slots
ahead), as decision 0436's first frame drawn after seconds of none is, and FellowEngine on (the present thread is its).

## Change

`fellow_command_queue_present()`: an empty submission waits on the frame's semaphore and signals the image's own; the
presentation waits on that. The frame's semaphore is then waited on by its queue, in order, before the slot signals it
again; the image's semaphore is signalled again only after its image is acquired again. One more `vkQueueSubmit` per
presented frame (counted: `rd_vk_present_relays`). `rendering/fellow/frame/present_image_semaphores` false brings the
old way back, for an A/B.

## Measurements

The brazier's view with the chandelier sized, the fix against the old way interleaved, ten rounds (job m298a): **hung 4
of 10 with the fix, hung or lost 4 of 10 without** (3 hung, 1 lost — its breadcrumbs: all eight of the frame's passes
done, up to the blit and the UI: the fault in work they do not mark). The fix leaves decision 0436 where it was.

Under synchronization validation (job m298a, one run each): with the fix no message at all; without it
`VUID-vkQueueSubmit-pSignalSemaphores-00067` twice, as in every earlier run. The write-after-write between two buffer
copies (job m297c2, both arms) came once in the old way's run and not in the fix's: intermittent; the buffer unnamed
even with the creator naming of milestone 298 (so not one of RenderingDevice's storage, uniform, vertex, index or
texture buffers: a staging block, by elimination one of the readbacks' — decision 0436 does not depend on it).

## Decision

KEEP: presentation without signalling a semaphore a presentation may still hold, as stock presents; the validation
layer silent on it. One empty submission a frame. Decision 0436 stays open (job m298b: NVIDIA's checkpoints before each
command, to name the one the GPU stops in).

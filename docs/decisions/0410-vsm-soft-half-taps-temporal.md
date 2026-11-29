# 0410 — Under a temporal filter the soft shadows' filter takes every other tap

Status: **KEEP**, on wherever the virtual shadow map's soft shadows are · Branch `fellow/geometry` · Setting:
`rendering/fellow/shadows/virtual/soft_half_taps_temporal` (on) · Code:
`servers/rendering/renderer_rd/forward_clustered/render_forward_clustered.cpp` (the header's bit 17 where the view has
TAA, FSR 2/3 or MetalFX's temporal upscaler), `fellow_virtual_shadow.h` · Check: `climb_look.gd` on the RTX (the
still hay cart and the square, two runs with every tap for the floor; the opaque pass)

## Problem

Decision 0400's soft shadows filter the penumbra with the light's whole penumbra kernel (12 taps at the showcase's
quality), its rotation turning with the pixel and the frame. Under a temporal filter the frames accumulate the
rotations anyway; the filter's taps are about half of the soft shadows' cost (decision 0400: half of them −0.25 ms).

## Change

Where the view has a temporal filter — TAA, FSR 2 (FellowEngine's FSR 3.1 runs in its mode), MetalFX's temporal
upscaler — the filter takes every other tap of the kernel (the header's bit 17, decision 0400's diagnostic variant 2).
Without one, every tap as before.

## Checks (RTX 5070 Ti Laptop, 1920 × 1080, the showcase under TAA)

* Pictures with every frame drawn, the still hay cart and the square (its people standing), three frames a second
  apart: outside the pixels where two runs with every tap differ (the fountain's spray, the fire), half the taps
  differ by 0.29-0.42 levels on average against 0.02-0.03 between the two runs — some 8 300 pixels over 6 levels in a
  frame, speckles along the penumbrae (their grain pixel by pixel); the penumbrae's look the same at 6× magnification.
* The setting itself, on against off (two runs each): the square's opaque pass 3.64-3.71 → 3.44-3.47 ms (its wall-clock
  frame 12.69-12.83 → 12.52-12.72 ms), the hay cart's orbit at 90°/s 4.22-4.26 → 3.86-3.91 ms (14.94-14.97 →
  14.61-14.65 ms) — the orbit's opaque pass now 0.4 ms over the cascades' alone instead of 0.6-0.8.

## Decision

KEEP on.

## Rejected (milestone 269)

* **Every other blocker-search tap as well** under a temporal filter (`debug/vsm_soft_variant` 8 — a quad's pixels
  taking taps 0, 2, 4, 6, 8, 10 of the kernel): the opaque pass −0.08 to −0.16 ms more, but the penumbrae grainier —
  31 000-33 000 pixels over 6 levels differ at the hay cart against 8 300 with half the filter's taps (the wheel's
  shadow on the kerb mottled). The search's blockers decide the penumbra's width, and half of them flicker it more
  than TAA settles. Kept as a diagnostic variant (bit 3).

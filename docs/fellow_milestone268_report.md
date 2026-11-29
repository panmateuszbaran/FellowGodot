# FellowEngine — milestone 268 report (the soft shadows' filter under a temporal filter)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0410.

The virtual shadow map's soft shadows (decision 0400) still cost the hay cart's fast orbit 0.6-0.8 ms more in the
opaque pass than the cascades' PCSS. Their filter's taps are half of that cost, and the showcase renders under TAA,
whose frames accumulate the filter's per-frame rotations anyway.

* **`shadows/virtual/soft_half_taps_temporal`** (on): where the view has a temporal filter (TAA, FSR 2/3, MetalFX's
  temporal upscaler) the filter takes every other tap of its kernel; without one, every tap.
* RTX, under TAA, the still hay cart and the square: the penumbrae's grain differs pixel by pixel (some 8 300 pixels
  over 6 levels in a frame, along the penumbrae; two runs with every tap differ by a tenth of that), their look the
  same at 6× magnification.
* The opaque pass on the square 3.64-3.71 → 3.44-3.47 ms, in the orbit 4.22-4.26 → 3.86-3.91 ms; the orbit's opaque
  pass now 0.4 ms over the cascades' alone.
* The regression suite 48/48 exact (the map off).
* Milestone 269 tried every other blocker-search tap too: 0.08-0.16 ms more off the opaque pass, but the penumbrae
  grainier (four times the differing pixels); rejected, kept as a diagnostic variant (decision 0410's Rejected).

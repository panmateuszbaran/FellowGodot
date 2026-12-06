# FellowEngine — milestone 329 report (what is left in the small rooms and in the local maps' soft shadows)

Status: **FINAL** (2026-12-06). Branch `fellow/geometry`. Decisions 0480 and 0481 re-measured and extended; no change to
the engine's behaviour (scene shader experiments 26 and 28, diagnostics). In the cloud (lavapipe) and on the RTX.

## GI's small rooms (decision 0480)

* **Against stock's SDFGI occlusion** (`Environment.sdfgi_use_occlusion`, never measured before): it does most of what
  `sdfgi/bounce_probe_visibility` does in GI Rooms' rooms — the room lit through a doorway +2.40 → +1.18 stops (the
  visibility +1.13), the closet's leak 0.043 → 0.017 (0.016) — and darkens GI Lab's room as much (0.24 → 0.35 stops off
  a pixel; 0.38). Only the visibility fixes the corridor (+1.62 → +0.48): its probes stand in its wall. Both together
  are the visibility alone within 0.05 stops.
* **The first bounce alone** against the path tracer's one bounce: the doorway room's is right (0.0006 against 0.0006),
  so the gather's rays do not leak through the partition; its excess is the further bounces, which come through
  SDFGI's probes — one or two for the room, the one by the doorway seeing the lit room: 3.8 times the path tracer's
  further light (12.3 times without the visibility). That is the probes' spacing. The corridor's first bounce is 0.69
  stops bright on its own.

## The local maps' soft shadows (decision 0481)

* Job m329a on the RTX (the osteria inside at 1080p): the soft filter on the blocker search's mip alone (experiment
  26) or every fourth tap under TAA (experiment 28) each take 0.2 ms of the soft path's 1.05 ms over the atlas; half
  the search's taps took under 0.1 (decision 0478). No counted part of the path is most of its cost — the path itself
  is, run by every pixel of the chandelier's room (and by a whole warp when one of its pixels takes it). Experiment
  28's picture is within 0.7 levels of the eight taps' under TAA: not worth a quarter of the samples for 0.2 ms.
* The regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one level).

## Next

1. GI: the corridor's first bounce (0.69 stops bright down a 1.2 m corridor of thin walls); SDFGI's further bounces in
   small rooms need probes closer than 1.6 m, or the screen gather's light fed back into the cells (Lumen's surface
   cache does the latter) — a larger piece of work.
2. The local maps' soft shadows cheaper only by doing the soft path less often: one lookup a 2 × 2 quad, or a
   half-resolution mask for the sized light — each changes the picture.

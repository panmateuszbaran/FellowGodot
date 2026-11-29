# 0406 — Casters smaller than a level's texel left off that level

Status: **KEEP**, on (1 texel) wherever the virtual shadow map is on · Branch `fellow/geometry` · Setting:
`rendering/fellow/shadows/virtual/min_caster_texels` (1) · Code: `servers/rendering/renderer_scene_cull.cpp`
(`_fellow_vsm_update`: `too_small()` in the static casters' changes, the dynamic casters' marks, the movers gone and
the passes' casters), `fellow_virtual_shadow.h` · Check: `climb_look.gd` on the RTX (the square, the demo, the hay
cart's orbit), `vsm_look.gd` on lavapipe

## Problem

Milestone 263's statistics, the static layers drawn taken apart: on the square by day 2.1 pages' static layers are drawn
a frame, 1.4 of them on the coarse levels (half-metre texels and up, 64 m pages and more), each drawing every static
caster over it — 152 of the frame's 198 static draws. They follow the casters that changed (0.1 a frame) or stopped
being dynamic (0.2: a landed bird, a set-down prop), whose boxes make every level's pages under them drawn again, the
coarse ones too, where such a caster's shadow is a fraction of a texel.

## Change

A caster whose box across the light (its shadow's extent) spans fewer than `min_caster_texels` of a level's texels is
not drawn on that level, and its changes — moving, appearing, settling, leaving — do not make that level's pages drawn
again. Its shadow there was under a texel: covering the texels' centres or not as it moved, now none. Applied to the
static and the dynamic casters alike.

## Checks (lavapipe)

* `vsm_look.gd`, the row, near, far and top views with 3 000 scattered boxes and the ball swinging, at 0, 1 and 2
  texels: every picture the same pixels (the lab's thinnest casters — a 4 cm pole, 5 cm slats, a 2 cm bar — are long
  across the light).

## Checks (RTX 5070 Ti Laptop, 1920 × 1080, the showcase; two runs each, alternating)

| view | texels | static draws | dynamic draws | shadow passes | GPU |
|---|---|---|---|---|---|
| the square by day | 0 | 198 (152 coarse) | 807 | 1.72-1.75 ms | 10.12-10.26 ms |
| | 1 | 101 (55) | 750 | 1.49-1.64 ms | 9.53-10.08 ms |
| | 2 | 76 (29) | 746 | 1.52-1.61 ms | 9.85-10.25 ms |
| the demo | 0 | 197 (140) | 309 | 0.98-1.05 ms | 7.63-8.27 ms |
| | 1 | 109 (52) | 289 | 0.86-0.93 ms | 7.50-8.24 ms |
| | 2 | 85 (29) | 276 | 0.90-0.92 ms | 8.14-8.29 ms |
| the hay cart's orbit, 90°/s | 0 | 311 (194) | 820 | 2.16-2.43 ms | 11.18-12.37 ms |
| | 1 | 172 (55) | 778 | 2.03-2.23 ms | 11.30-12.24 ms |
| | 2 | 142 (30) | 772 | 2.18-2.20 ms | 12.18-12.20 ms |

Within each round 1 texel saves 0.11-0.23 ms of the shadow passes in every view; 2 saves no more. Pictures of the square
(6, every frame drawn) and of the cart (3) at 1 and 2 texels against 0: where they differ, as much as two runs at 0
differ — the brazier's flames and smoke, the chimneys' smoke, the fountain's spray.

## Decision

KEEP at 1 texel.

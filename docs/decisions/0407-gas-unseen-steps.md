# 0407 — Gas volumes no view's ray reaches stepped less often

Status: **KEEP** (the node's property, 1 by default; the showcase uses it) · Branch `fellow/geometry` · Node property:
`FellowGasVolume3D.unseen_step_interval` (1: every tick; the showcase's osteria fire and brazier 3, its chimneys 4) ·
Code: `servers/rendering/renderer_rd/effects/fellow_gas.{h,cpp}` (the trace pass's seen bits read back,
`volume_seen_usec()`), `shaders/effects/fellow_gas_render.glsl` (binding 13),
`modules/fellow_fluid/fellow_gas_volume_3d.{h,cpp}` · Check: `climb_look.gd` on the RTX (`--gas_set`, the gas volumes
awake and unseen listed, the wall clock's frame), the regression suite's fire

## Problem

The showcase's frame on the RTX spends more on its gas volumes than any pass but the opaque one, and the viewport's
GPU time does not show it (the steps run before the view's passes): from the first to the last timestamp the square by
day takes 13.2-13.4 ms, 12.6 ms with the osteria's fire asleep, 11.1-12.2 ms with every volume asleep; at the hay cart
13.9 → 12.8 → 11.9-12.3 ms. The osteria's fire burns inside its room, where neither view sees it, within its 45 m
`sleep_distance`; `sleep_offscreen` (milestone 217) looks at the camera's frustum only, and the room is in it from the
square — behind walls. Asleep, the fire's light would stop flickering through the door and the windows.

## Change

* The trace pass (per pixel at half resolution, every volume the ray crosses up to the depth buffer) sets a volume's
  bit when a ray reaches it in front of the scene's depth; the bits are read back, and each volume's last time seen is
  kept (any thread).
* `unseen_step_interval` (1-8): while no view's ray has reached the volume for a quarter of a second, it is stepped one
  physics tick in that many, by the time of the ticks between (its emitters, forces and burning by the same time). It
  keeps going — its flames' light, its sound, its burning objects — at a fraction of the cost; seen again, it is stepped
  every tick a quarter of a second later.

## Checks (RTX 5070 Ti Laptop, 1920 × 1080, the showcase)

The volumes awake and unseen over the measured frames (`climb_look.gd`): from the square and at the hay cart the
osteria's fire unseen in all 600, the brazier and the chimneys in view seen in all; from the osteria's door and inside
the brazier unseen in all, the fire seen; in the orbit the fire unseen 508 of 840, the brazier 404, the chimney behind
the cart 492 of 560.

| view | the gas steps' timestamps, every tick → unseen ones fewer | the wall clock's frame, every tick → fewer (three rounds) |
|---|---|---|
| the square by day | 2.63-2.90 → 1.92-2.05 ms | 13.18-13.71 → 12.08-12.85 ms |
| the hay cart, still | 2.17-2.46 → 1.41-1.50 ms | 13.17-14.01 → 12.53-13.33 ms |
| the hay cart's orbit, 90°/s | 2.35-2.72 → 1.61-1.77 ms | 14.30-15.57 → 14.26-14.97 ms |
| the osteria's door | 2.19-2.44 → 1.79-2.01 ms | — |
| inside the osteria | 2.35-2.45 → 1.79-1.98 ms | 11.03-11.86 → 11.16-11.47 ms |

The laptop's GPU drifts between runs by more than the difference in a single pair (the viewport's own GPU time 7.85 to
8.77 ms inside with nothing else changed), so a pair can come out reversed; the frame's part outside the viewport's
passes (the wall clock less the viewport's GPU time) falls by 0.45-0.96 ms in every pair. Pictures: where they differ,
the gas volumes themselves (their flames and smoke follow another history of steps: chaotic, not worse).

The regression suite (its fire scene's volume seen, stepped every tick): 48 of 48 exact.

## Decision

KEEP: the property (1 by default: every tick, as before) and the showcase's use of it (the osteria's fire and the
brazier 3, the chimneys 4).

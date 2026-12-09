# 0523 — The wind's sheen on Mobile and Compatibility

Status: **KEEP** (the material's `wind_sheen`, as on Forward+) · Branch `fellow/geometry` · Code:
`forward_mobile/scene_forward_mobile.glsl` (a varying at location 10), `drivers/gles3/shaders/scene.glsl` ·
Check: `benchmarks/tools/lavapipe/foliage_push.gd --sheen=<v>` on the three renderers, the regression suite

## Problem

Decisions 0521 and 0522 brought the wind's displacement to Mobile and Compatibility without the sheen: Forward+ makes
a bent plant lighter (`albedo × (1 + WIND_SHEEN × bend)`, decision 0125), which is what shows the gusts' waves rolling
over a meadow; on the other two renderers a meadow in a gusty wind looked flatter than on Forward+.

## Change

* Mobile: the vertex shader passes `WIND_SHEEN × bend` (the bend `fellow_wind_offset()` already returns) in a varying
  at location 10 — free among Mobile's varyings, so the material's own varyings keep their locations (Forward+ moved
  them up one for its 15) — and the colour passes multiply the albedo by one plus it before the lighting.
* Compatibility: the same varying, and the same multiplication of the linear albedo (after the renderer's conversion
  from sRGB, as the others' albedo is linear).
* Only materials with the render mode `fellow_wind`; zero without a wind (no bend).

## Measurements

lavapipe and llvmpipe, `foliage_push.gd --wind=6 --pushers=0`, the side view at 1.6 s, the grass's pixels (85 000 of
129 600), `wind_sheen` 0.6 against 0:

| renderer | grass's mean luma, sheen 0 → 0.6 | pixels changed |
|---|---|---|
| Forward+ | 103.6 → 107.2 (+3.4 %) | 65.0 % |
| Mobile | 102.5 → 105.9 (+3.3 %) | 64.4 % |
| Compatibility | 119.1 → 123.3 (+3.5 %) | 64.7 % |

Without a wind Mobile's meadow is identical to milestone 365's build. The regression suite's Forward+ `meadow`
identical; `mobile/meadow` and `compatibility/meadow` re-blessed (their grass a little lighter where it bends, as
Forward+'s; looked at side by side with Forward+'s golden).

## Decision

KEEP.

## Not done

* Mobile's motion vectors (OpenXR's application space warp) for the wind.

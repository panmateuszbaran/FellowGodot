# 0411 — The clouds' fine steps longer deep in a cloud

Status: **REJECT** (taken out) · Branch `fellow/geometry` · Code (taken out): `shaders/effects/fellow_clouds.glsl`
(the trace's fine steps), `effects/fellow_clouds.cpp`, the setting `rendering/fellow/post/clouds/deep_steps` · Check:
`climb_look.gd` on the RTX (the clouds' pass on the square)

## Problem

The clouds' pass is the showcase's fifth-largest: 1.21-1.29 ms on the square by day at 1080p, 0.35-0.40 ms of it
without the realism (decision 0324's finer octaves and 12-21 m steps), 0.18-0.20 ms without the detail.

## Tried

Deep in a cloud — where under a quarter of the light behind it still shows (T < 0.25), so that a sample counts for a
quarter or less — the fine steps twice as long. On the RTX (two runs each): the clouds' pass 1.26-1.31 ms without,
1.26-1.27 ms with; the frame the same. The rays that cost are not the ones that sink into thick cloud (they stop at
T < 0.01 within a few steps anyway) but the ones through thin and broken cloud, where T stays high.

## Decision

REJECT. The realism's cost is spread over the thin cloud's samples and their light marches (eight samples towards the
sun, three to the layer's top, each a density with its octaves).

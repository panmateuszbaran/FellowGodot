# 0450 — Under a temporal filter the positional soft shadows' filter takes every other tap

Status: **KEEP as an option, off** (`rendering/fellow/shadows/positional_soft_half_taps_temporal`, read every frame) ·
Branch `fellow/geometry` · Code: `servers/rendering/renderer_rd/shaders/scene_forward_lights_inc.glsl` (the omni and
spot lights' PCSS filters), `scene_data_inc.glsl` (bit 19), `servers/rendering/renderer_rd/renderer_scene_render_rd.cpp`,
`storage_rd/render_scene_data_rd.*`, `servers/rendering/fellow_settings.*` · Check: a sized omni and spot light over
boxes under TAA on lavapipe; the osteria inside (`climb_look.gd --program=osteria --view=inside`, the chandelier sized
0.84 m) on the RTX 5070 Ti laptop at 1080p (jobs m301a, m301b, m301f)

## Problem

Decision 0436 is closed (decision 0446), so the osteria's chandelier could have its size back — soft shadows from an
omni light, its hams', its hood's and the people's — but a sized omni light costs 0.8 ms of the osteria's frame at
1080p on the RTX (8.77 ms a point, 9.59 sized: job m301b). Its soft shadows are Godot's PCSS: a blocker search of the
penumbra kernel's taps (12 at the showcase's "medium" quality), then a filter of as many, against a point light's 8
filter taps. Decision 0410 halved the virtual shadow map's filter under a temporal filter; the same for the
positional lights?

## Change

`rendering/fellow/shadows/positional_soft_half_taps_temporal` (off): where the view has a temporal filter (TAA,
FSR 2/3, MetalFX's temporal upscaler; the scene data's bit 19), the PCSS filter of omni and spot lights takes every
other tap of the kernel — the even ones on even frames, the odd ones on odd frames — and divides by the taps taken. The
kernel's rotation already turns with the frame; the frames between fill in the rest. The blocker search keeps every tap
(decision 0410's rejected variant: half of the blockers flicker the penumbra's width). Without a temporal filter, or
off, every tap as before.

## Measurements

Lavapipe, a sized omni and spot light over a floor and three boxes, TAA on, the 90th frame: off and on differ by at most
11 levels, 0.26 % of the pixels by more than 2 — in the penumbrae.

The RTX, the osteria inside at 1080p (TAA, the chandelier 0.84 m), GPU time a frame, 600 frames a run, interleaved:

| | runs | mean |
|---|---|---:|
| the chandelier a point | 8.70, 8.80, 8.82 | 8.77 |
| sized, every tap | 9.56, 9.55, 9.56 (m301a); 9.59, 9.57, 9.62 (m301b) | 9.58 |
| sized, half the filter's taps | 9.44, 9.53, 9.46, 9.54 (m301a); 9.53, 9.54, 9.52 (m301b) | 9.51 |

Every run with the half taps under every run without: **−0.06 ms**, 8 % of what the light's size costs. The frames (job
m301f: every frame drawn, the fire hidden — its light flickers the room differently every run; two runs off, one on):
two runs with every tap differ by 1-2 levels over the whole room (the candles' flicker, a random phase each run); the
penumbrae — the hams' shadow on the wall, the benches' on the floor — look the same, magnified four times the half taps'
a little grainier: the high-frequency part of the hams' penumbra (each pixel against the mean of its 3 × 3) 0.559
against 0.525 and 0.524 for the two runs with every tap.

## Decision

KEEP as an option, **off**: 0.06 ms for a little more grain in every soft penumbra is not worth changing the image by
default (decision 0410's −0.2 to −0.35 ms for the sun was). The filter is not where a sized light's cost is: its
blocker search and filter run at nearly every pixel the light reaches, where a point light's filter is skipped by the
positional pyramid's early-outs (decision 0005); decision 0451 tried those for the PCSS — exact, but slower.

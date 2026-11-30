# 0433 — The screen gather's contact detail, and the screen-space effects on top of it, against the path tracer

Status: **REJECT** (`rendering/fellow/sdfgi/screen_gather_contact`: left in, off) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/effects/fellow_sdf_gather.glsl` (`contact_visibility()`, MODE_RESOLVE),
`effects/fellow_sdf_gather.{h,cpp}`, `forward_clustered/render_forward_clustered.cpp`, `servers/rendering/fellow_settings.*`
· Check: decision 0308's method on the RTX 5070 Ti laptop (`run_benchmarks.py --mode capture`, 1280 × 720, linear EXRs,
the exposure frozen, 600 frames; `benchmarks/tools/gi_reference_compare.py` against the path tracer's 16 bounces) —
sessions `m291a_capture` (jobs m291a, m291b), GPU time `m291b_perf`; GI Lab on lavapipe

## Problem

Decisions 0308 and the gap analyses since (m269, m273, m283) listed the screen gather's contact detail as GI's next
step: its probes (one per 16 × 16 pixels) start their rays off their surface — SDFGI's normal bias and half a cell, about
0.3 m with its default 0.2 m cells — and the pixels interpolate the probes at their tiles' corners, so nothing nearer
than that occludes their light: corners, creases, the ground round a foot or under a bench. Lumen answers the same gap
with short screen traces and its short-range ambient occlusion.

## Change (tried)

`sdfgi/screen_gather_contact` (strength, 0 off) and `screen_gather_contact_reach` (0.3 m): in the gather's resolve,
each pixel's light times the share of the hemisphere over it, cosine-weighted, that the depth buffer leaves open within
the reach — horizon-based (GTAO's integral: two slices a pixel turned by the pixel and the frame, six samples each way,
spaced quadratically), its occluders fading out towards the reach. It applies to the ray-traced gather too. Off: the
shader multiplies by 1, the image unchanged (the regression suite: 49 of 49 exact).

## Measurements

Bias / error in stops against the reference (mean log₂ of the luminance ratio, and its mean magnitude, over 4 × 4
pixel blocks the reference lights), per scene (cameras averaged) and over all 22 cameras (GI Lab's sealed box left out):

| | Bistro exterior | Bistro interior | GI Lab | GI Arcade | Sponza | all |
|---|---:|---:|---:|---:|---:|---:|
| the gather | −0.55 / 0.63 | −0.05 / 0.12 | +0.01 / 0.10 | −0.38 / 0.42 | +0.05 / 0.45 | **−0.16 / 0.35** |
| the gather + the contact detail (0.3 m) | −0.60 / 0.67 | −0.06 / 0.12 | −0.03 / 0.11 | −0.45 / 0.47 | +0.01 / 0.46 | −0.20 / 0.37 |
| the same, reach 0.5 m | −0.62 / 0.68 | −0.07 / 0.12 | −0.03 / 0.11 | −0.46 / 0.48 | +0.01 / 0.46 | −0.21 / 0.38 |
| the gather + SSAO | −0.60 / 0.67 | −0.07 / 0.12 | −0.03 / 0.11 | −0.42 / 0.45 | +0.03 / 0.45 | −0.19 / 0.37 |
| the gather + SSIL | −0.61 / 0.69 | −0.01 / 0.13 | −0.02 / 0.14 | −0.38 / 0.42 | +0.02 / 0.47 | −0.18 / 0.38 |
| the gather + SSAO + SSIL as the showcase sets them | −0.63 / 0.70 | −0.02 / 0.13 | −0.02 / 0.14 | −0.39 / 0.42 | +0.01 / 0.47 | −0.19 / 0.38 |

The contact detail makes the light darker everywhere it can and closer to the truth only where the gather was too bright
(two of Sponza's cameras: +0.40 → +0.36, +0.48 → +0.46); where the gather was right (GI Lab's room: −0.01 / 0.19) it
moves away (−0.07 / 0.21), and where it was too dark (Bistro's street, the arcade) more so. The gather's errors are not
missing contact occlusion: they are broad — its light in the shade outdoors is half a stop to a stop too dark (Bistro's
street, GI Arcade's gallery and shutters, as decision 0308 found SDFGI's) — and the contact detail adds to them. A longer
reach is worse. So is each of the screen-space effects on top of the gather: SSAO by darkening as the contact detail
does, SSIL by adding light where the interiors were right; together, as the rooftops showcase has them, 0.38 stops off a
pixel against the gather's 0.35.

Its cost: Sponza's flythrough at 1080p, three runs each alternating, the frame's GPU time 6.73-6.78 ms with the gather,
7.33-7.43 with the contact detail (+0.6 ms: 24 depth samples a pixel at the internal resolution).

## Decision

REJECT: the contact detail stays in, off — measured against the path tracer it moves the gathered light away from the
truth. The next step for the gather is its light in outdoor shade (Bistro's street, the arcade: 0.4-0.6 stops too dark),
not its contact detail (milestone 292).

The rooftops showcase keeps its SSAO and SSIL over its gather for now: on the RTX (`climb_look.gd
--env_set=ssao_enabled:false,ssil_enabled:false`) the square by day and at night, the osteria inside and from its door
and the brazier look the same without them to the eye, and the square's frame takes 0.3-0.4 ms less of the GPU
(9.48-9.93 against 9.95-10.20 ms) — a choice for the showcase's owner, whose look it is.

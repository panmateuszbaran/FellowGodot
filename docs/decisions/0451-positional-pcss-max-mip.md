# 0451 — The positional lights' soft shadows decided from the atlas's pyramid

Status: **REJECT** (`rendering/fellow/shadows/positional_pcss_max_mip`, removed; the patch kept outside the tree) ·
Branch `fellow/geometry` (commit 90245cb24c, then removed) · Code (removed):
`servers/rendering/renderer_rd/shaders/scene_forward_lights_inc.glsl` (the omni and spot lights' PCSS),
`scene_data_inc.glsl` (bit 20), `storage_rd/render_scene_data_rd.*`, `servers/rendering/fellow_settings.*` · Check: a
test scene of two sized omni lights and a sized spot light on lavapipe (off against on, the diagnostics' shares,
`debug/scene_shader_experiments` 8); the regression suite's new `soft_lights` scene; the osteria inside on the RTX 5070
Ti laptop at 1080p, the chandelier sized 0.84 m (job m301h)

## Problem

The osteria's chandelier given a size costs 0.8-0.9 ms of the frame at 1080p on the RTX (decision 0450; 8.77 → 9.58 ms),
of which halving its filter's taps took back 0.06. A point light's shadow is 8 filter taps that the positional atlas's
min/max pyramid (decision 0005, `shadows/positional_max_mip`) skips where its texels decide them all — lit, or in the
umbra. A sized light's (Godot's PCSS: a blocker search of 12 taps, then a filter of 12) has no such early-out: the
search and the filter run at every pixel the light reaches. The diagnostics on lavapipe: the filter ran in 92 % of the
calls of the test scene.

## Change (tried)

`rendering/fellow/shadows/positional_pcss_max_mip` (with `shadows/positional_max_mip`; the scene data's bit 20), for
omni and spot lights with a size, as decision 0005 does for the sun's PCSS:

* before the blocker search: the box of the atlas its taps can read; no texel there closer to the light than the
  receiver — no blocker, lit; every texel closer — the blocker average is at most their largest, which bounds the
  penumbra and with it the filter's region; every texel of that closer than the biased receiver — every filter tap 0;
* after the search: the filter's region; every texel farther than the biased receiver, lit; every one closer, 0
  (decision 0039's margin for the comparison sampler).

A spot light's regions are boxes around its coordinate (clamped to its rect, as the taps are). An omni light's taps
are directions within atan(size × scale / distance) of the receiver's — a cap of the sphere — and the paraboloid
(xy / (1 + |z|)) is the stereographic projection, which maps a cap to a disk: its diameter along the direction's xy
runs from tan((α − θ) / 2) to tan((α + θ) / 2), α the direction's angle from the pole; caps that reach the rim (a tap
could fall in the other paraboloid) were left to the taps; the filter's cap widened for the normal bias (asin of the
angle over 1 − |bias|).

## Measurements

Exact: the test scene the same off and on, with TAA and without (0 pixels); the regression suite's new `soft_lights`
(below) the same with it on, off, and with FellowEngine off.

The diagnostics' shares in the test scene (the PCSS calls): the search skipped in 0 → 5.5 %, decided by it or after it
without the filter 7.7 → 20.5 %, the filter run in 92.3 → 74.0 %. The floor stayed mostly blue (the filter run), in
bands that follow the pyramid's windows: stock's blocker search compares the atlas with the receiver's depth unbiased,
so a receiver the light sees at a slant finds its own surface a few texels away as blockers — a tiny penumbra, a filter
of a few texels that comes out lit — and the box around those taps (the cap's box, 1.5 texels for the bilinear
footprint, rounded up to the pyramid's window) holds the receiver's own surface closer to the light than the biased
receiver: the pyramid cannot tell that every tap will be lit.

The RTX, the osteria inside at 1080p, GPU time a frame (600 frames a run), four rounds interleaved:

| round | the chandelier a point | sized, off | sized, on | sized, on, with decision 0450's half taps |
|---|---:|---:|---:|---:|
| 1 | 8.34 | 9.40 | 9.84 | 9.73 |
| 2 | 8.82 | 9.75 | 9.77 | 9.78 |
| 3 | 8.76 | 9.69 | 9.84 | 9.75 |
| 4 (the laptop's clocks lower) | 7.99 | 8.55 | 9.04 | 9.29 |
| mean | 8.48 | 9.35 | 9.62 | 9.64 |

On is slower in every round (+0.02 to +0.49 ms, +0.27 on average): the early-outs fire too rarely in the osteria for
the boxes' arithmetic (a dozen transcendental functions an omni call) and the pyramid's three reads at every pixel to
pay for themselves.

## Decision

REJECT, removed. A sized light's soft shadows cost what stock's PCSS costs; where that is too much, the light stays a
point (the osteria's chandelier, `--chandelier_size` for a look at it). Kept: the regression suite's `soft_lights`
scene (two sized omni lights, paraboloids and a cube, and a sized spot light) in `base` and in `stock`, which checks
that FellowEngine's default options leave stock's soft shadows of positional lights exact.

Not tried: the boxes without transcendental functions (z changes by at most the cap's angle, so the image lies within
θ / (1 + |z| − θ) of the direction's projection) — the shares above bound what any version of these early-outs can save
in such scenes (the filter still runs in three calls of four).

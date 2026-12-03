# 0457 — Positional soft shadows: a blocker that is only the receiver's own surface is no blocker

Status: **KEEP** (`rendering/fellow/shadows/positional_receiver_plane`, on, read every frame; changes the image a little;
off with FellowEngine or its shadows disabled: stock's) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/scene_forward_lights_inc.glsl` (`fellow_rp_reference()`, the omni and spot lights'
PCSS), `scene_data_inc.glsl` (bit 23), `servers/rendering/renderer_rd/storage_rd/render_scene_data_rd.*`,
`servers/rendering/fellow_settings.*` · Check: a sized omni light (and a sized spot light) over a floor, a ramp, a wall
and boxes on lavapipe against 64 shadowed lights spread through the light's ball, with the PCSS diagnostics
(`debug/scene_shader_experiments` 8: the share of PCSS calls that run the filter); the regression suite's `soft_lights`

## Problem

Decision 0451 found why a sized omni light costs 0.8-0.9 ms in the osteria: Godot's PCSS blocker search compares each
tap with the receiver's depth unbiased, and an omni light's depth is the distance from the light, so a receiver the
light sees at a slant — almost every surface — finds its own surface a few texels away as blockers. The filter then
runs at nearly every lit pixel (in the test scene 76 % of the PCSS calls), comparing the receiver with itself: mostly
lit, with a speckle of self-shadowing on lit faces. The pyramid could not tell the receiver's surface from a real
blocker (decision 0451); the receiver's own plane can.

## Change

`rendering/fellow/shadows/positional_receiver_plane` (on): the receiver's geometric normal from the pixel's position
derivatives (`vertex_ddx`, `vertex_ddy`), in light space. In an omni light's search each tap is also compared with the
receiver's plane along the tap's direction (where the ray from the light along it meets the plane, plus the shadow
bias, when that is closer to the light than the receiver); a spot light's plane is affine in the atlas's coordinates (a
projective map keeps planes planes). Where no tap is closer to the light than both the receiver and its plane, every
blocker found was the receiver's own surface: lit, without the filter. Otherwise stock's blocker average, penumbra and
filter, unchanged.

Tried first: the plane in the blocker average and in the filter's comparisons too. Closer to the reference on average
(0.28 levels off a pixel against stock's 0.41, its 99th percentile 6 against 9), but the blocker average without the
receiver's own taps made contact shadows wider and lighter than the reference — stock's self-blockers had been pulling
the penumbra in near contacts — and grainier with the same taps. Rejected for this.

## Measurements

Lavapipe, 960 × 540, the omni light (radius 0.4 m) 2-2.5 m from the scene, 32 penumbra taps:

| | the filter runs in | mean / 99th percentile of the error against the reference |
|---|---|---|
| stock | 75.8 % of the PCSS calls | 0.41 / 9 |
| **receiver plane, deciding only "no real blocker"** | **20.4 %** | 0.42 / 9 |
| (the plane in the estimate and the filter too) | 20.4 % | 0.28 / 6 |

The picture: 1 550 pixels changed, by at most 12 levels — lit faces of the boxes that stock had darkened with their own
self-shadowing speckle. The sized spot light: no change at all (its search compares with the biased depth in the
perspective projection, where a surface's own depth varies less than the bias: the filter ran in 21-30 % of its calls,
in real penumbrae, with and without). The regression suite's `soft_lights`: 804 pixels over 2 levels, at most 28, the
lit faces of the boxes and the ball smoother; `sphere_off` (this off too) still matches stock.

The GPU time was not measured (the GPU not in use): the filter's taps are spared in nearly three of four of the calls
that ran them (75.8 % → 20.4 % of the calls); the RTX job is ready (m306a).

## Decision

KEEP, on: lit surfaces no longer shadow themselves under a sized omni light, and four PCSS calls in five skip the
filter. To be timed on the RTX.

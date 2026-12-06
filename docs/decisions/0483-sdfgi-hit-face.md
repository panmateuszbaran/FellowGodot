# 0483 — Which face of a hit cell lights an SDFGI ray (walls thinner than a cell)

Status: **KEEP as an option** (`rendering/fellow/sdfgi/hit_face`, 0: stock's) · Branch `fellow/geometry` · Code:
`shaders/effects/fellow_sdf_gather.glsl` (`trace()`), `shaders/environment/sdfgi_integrate.glsl`
(`fellow_hit_normal()`, the probes' rays), `effects/fellow_sdf_gather.{h,cpp}`, `environment/gi.{h,cpp}` (the probe
pass's push constant: 16 bytes more, 128 in all), `forward_clustered/render_forward_clustered.cpp`,
`servers/rendering/fellow_settings.{h,cpp}` · Check: GI Rooms, GI Lab and GI Arcade against the path tracer on
lavapipe; GI Rooms' new `--corridor_wall`; FellowBench's new `--debug_draw`; the regression suite

## Problem

Decision 0480's GI Rooms corridor (1.2 m wide, 10 cm walls and roof, open at its sunny end) was +1.60 stops above the
path tracer with the screen gather, and its first bounce alone +0.69 — 50 times the path tracer's light on its far
wall. The same corridor with its walls and roof thickened outwards to 30 cm (`--corridor_wall=0.3`, the inside the
same): the gather's first bounce 0.0117 against the path tracer's 0.0128 — right. A wall thinner than SDFGI's cell (20
cm) leaked its sunlit outside to its inside.

SDFGI keeps a cell's light by face (six directions), and a ray that ends at a cell (a screen gather's, a probe's) takes
the faces the distance field's gradient at the end points along. Beside a wall thinner than a cell, with empty cells on
both its sides at the same distance, the gradient often points to the wall's far side: the ray took the light of the
face it cannot see.

## Change

`sdfgi/hit_face`, for the screen gather's rays and SDFGI's probes' rays:

* 0 (Gradient): stock's.
* 1 (Gradient Facing The Ray): the gradient, turned round where it faces away from the ray (the near side's face, by
  the gradient's own weights).
* 2 (Towards The Ray): the faces towards the ray, weighed by how much they face it.

Tried first: 1 as "the faces towards the ray where the gradient faces away" — the same numbers as turning it round.

## Measurements

Lavapipe, 320 × 180, against sixteen path-traced bounces, the screen gather, bias / error in stops:

| | 0 (stock) | 1 | 2 |
|---|---|---|---|
| GI Rooms, the corridor | +1.60 / 1.67 | +0.79 / 0.95 | +0.04 / 0.48 |
| the room lit through a doorway | +2.40 / 2.43 | +2.46 / 2.49 | +1.61 / 1.73 |
| the lit room | +0.26 / 0.35 | +0.24 / 0.35 | −0.19 / 0.39 |
| GI Lab, the room | −0.10 / 0.24 | −0.24 / 0.34 | −0.87 / 0.89 |
| the dark room | −0.05 / 0.19 | −0.16 / 0.24 | −0.72 / 0.73 |
| outside | −0.00 / 0.02 | −0.00 / 0.02 | −0.04 / 0.04 |

2 weighs a matte surface's light by the cosine of the ray's angle (a matte surface's light is the same from every
side): darker everywhere a ray grazes. 1 halves the corridor's leak and darkens GI Lab's room — whose walls are 30 cm,
whose table top is 5 cm — as decision 0480's visibility did: the leaks had hidden the gather's own deficit there.

That deficit is SDFGI's bounce feedback. Environment's `sdfgi_bounce_feedback` is 0.5 by default; 1.0 is the physical
value (the next bounce is the light times the albedo), which decision 0434 found 0.74 stops too bright in GI Lab's
room and the sealed box lit — through the leaks. With the leaks closed:

| | the gather | the visibility (0480), 1, feedback 0.5 | **the visibility, 1, feedback 1.0** |
|---|---|---|---|
| GI Rooms (three views, mean error) | 1.48 | 0.74 | **0.80** |
| the corridor | +1.60 / 1.67 | −0.45 / 0.52 | −0.37 / 0.47 |
| the room lit through a doorway | +2.40 / 2.43 | +1.11 / 1.32 | +1.52 / 1.59 |
| the lit room | +0.26 / 0.35 | −0.08 / 0.37 | +0.29 / 0.35 |
| the closet (black in the path tracer; luminance) | 0.0429 | 0.0087 | 0.0099 |
| GI Lab (three views, mean error) | 0.15 | 0.22 | **0.15** |
| the room | −0.10 / 0.24 | −0.30 / 0.39 | +0.17 / 0.20 |
| the dark room | −0.05 / 0.19 | −0.19 / 0.27 | +0.17 / 0.23 |
| the sealed box (black; luminance) | 0.0069 | 0.0025 | 0.0032 |
| GI Arcade (four views, mean error) | 0.38 | 0.39 | **0.27** |
| the gallery under the awnings | −0.58 / 0.62 | −0.60 / 0.64 | −0.37 / 0.43 |
| the shutter's shade | −0.81 / 0.81 | −0.83 / 0.83 | −0.53 / 0.54 |

(GI Arcade with feedback 1.0 alone: 0.25 — its cloth's shade wanted more bounce, and has no thin wall to leak.)

The three together are as good as or better than the gather in every scene, and far better in small rooms: the
corridor's leak gone, the doorway room's a third, the closet's light a quarter, the arcade's shade under its awnings
0.2-0.3 stops nearer. Separately, each fix or the feedback alone makes one scene worse.

The image regression suite with the release template (the setting 0): 71 of 71 as their goldens (`gi_cover` within its
known one level). GPU time: a dot product a ray (not measured; the GPU paused).

## The showcase on the RTX (job m331a)

Milestone 331's build, the showcase at 1080p: SDFGI as it is (with the screen gather) against the three together
(`bounce_probe_visibility`, `hit_face` 1, `--env_set=sdfgi_bounce_feedback:1.0`), and the same views path-traced on the
RTX (`raytracing_gi_reference` 16 in place of SDFGI; `docs/showcase/gi_tight_m331.jpg`; the osteria's inside did not
finish its path tracing within the job's five minutes).

| | as it is | the three together |
|---|---|---|
| the osteria inside, the frame's GPU time (four runs) | 9.17-9.93 ms | 8.98-9.65 |
| SDFGI's pass (the passes' timestamps, three runs) | 0.149-0.162 | 0.208-0.224 (`hit_face` 1 alone: 0.161-0.167) |
| the osteria from its door, against the path tracer (the pictures' luminance, mean error in stops) | 1.00 | 0.92 |
| the doorway's inside alone | 0.75 | 0.71 |
| the square | 0.33 | 0.31 |
| the pictures' mean difference (levels of 255): inside, the door, the square | | 0.46, 1.26, 0.75 |

The showcase has few walls thinner than a cell, and the three change it little: a little nearer the path tracer in both
views, for 0.06 ms of SDFGI's pass (the visibility's; `hit_face` 0.01). (The path tracer is darker than SDFGI's frames
overall — a whole stop from the door — so the pictures' errors are mostly their exposure's, not the leaks'.)

## Decision

KEEP as an option (0 by default: SDFGI's scenes as before, the feedback being the scene's choice). For SDFGI with the
screen gather: `sdfgi/bounce_probe_visibility` on, `sdfgi/hit_face` 1 and the Environment's `sdfgi_bounce_feedback` 1.0
— together, not one at a time. Whether that becomes the showcase's (its osteria's interior, its square's arcades) is the
owner's call; the next step is the showcase's views with it against the path tracer.

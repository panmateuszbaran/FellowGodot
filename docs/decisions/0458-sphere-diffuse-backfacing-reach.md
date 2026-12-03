# 0458 — A sized light's sphere diffuse no longer cut by the backfacing skip

Status: **KEEP** (a fix of decision 0456: `rendering/fellow/lights/sphere_light_diffuse` with
`rendering/fellow/shadows/skip_backfacing_positional`, both on; stock's image unchanged) · Branch `fellow/geometry` ·
Code: `servers/rendering/renderer_rd/shaders/scene_forward_lights_inc.glsl` (`fellow_backfacing_reach()`, the omni and spot
lights' backfacing skips) · Check: decision 0456's rough spheres and floor under a sized omni light on lavapipe, a far
and a near light, against 512 isotropic point lights through the light's ball; the regression suite's `soft_lights`

## Problem

Decision 0456 gave a sized omni or spot light a sphere's N·L: N·L above the surface's horizon, below it a spline that
reaches 0 only at N·L = −sin θ (θ the light's angular radius). FellowEngine's backfacing skip
(`shadows/skip_backfacing_positional`, on since decision 0005) returns from the light before its shadow and
shading where stock's N·L is 0 — where N·L + A ≤ 0, A = 1 − cos θ. Between −sin θ and −A the spline still lights
the surface, and the skip cut it off: a hard terminator a little before the sphere's light ends, where the light still
gave 0.03-0.06 of what it gives a surface facing it (a light of radius 0.6 m 1.5 m away: the spline's value at the cut
0.06; 0.4 m 2.5 m away: 0.03). The spheres of decision
0456's check had it; its measurements included it.

## Change

The skips take the light's reach below the horizon from `fellow_backfacing_reach()`: A for stock's N·L, sin θ (as
`light_compute()` derives it from A) where the sphere's diffuse is on. Where the skip still returns, the spline is 0:
the picture is the one without the skip.

## Measurements

Lavapipe, 960 × 540, linear tonemapping, no shadows or specular (decision 0456's scene): the error against the
reference over the lit pixels (mean |error| · the mean signed error relative to the reference · the 99th percentile ·
the largest).

| | point | stock, sized | 0456 as it was | **fixed** |
|---|---|---|---|---|
| the light 2.2-2.8 m away, radius 0.4 m | 0.12 · −0.2 % · 1 · 23 | 0.37 · +1.0 % · 3 · 18 | 0.13 · +0.2 % · 3 · 18 | **0.12 · +0.3 % · 3 · 9** |
| the light 1.2-1.9 m away, radius 0.6 m | 0.70 · −1.3 % · 22 · 66 | 2.23 · +4.3 % · 17 · 50 | 0.68 · +0.4 % · 14 · 50 | **0.57 · +1.1 % · 12 · 21** |

The fixed picture is the same as with the skip off (0 levels): the skip now leaves out only what adds nothing. The
spheres' terminators soft as the reference's, no longer cut (1 840 and 3 009 pixels changed, by up to 25 and 69
levels). A little brighter on the whole: the band's light is back, and across the horizon the reference (a ball of
points, denser at its centre than a sphere light's disk) is darker than the spline.

The regression suite: `soft_lights` 0.3 % of its pixels brighter by up to 21 levels (the big ball's terminator softer, a
box's face turned just away from the sized omni light faintly lit), blessed in `base` and `sun_disk` after a look;
`sphere_off` still matches `stock_soft` exactly.

## Decision

KEEP: the fix of decision 0456 it should have had; no setting of its own.

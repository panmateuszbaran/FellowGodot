# 0456 — The diffuse light of sized omni and spot lights as a sphere's

Status: **KEEP** (`rendering/fellow/lights/sphere_light_diffuse`, on, read every frame; changes the image; off with
FellowEngine or its lights disabled: stock's) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/scene_forward_lights_inc.glsl` (`light_compute()`), `scene_data_inc.glsl` (bit
22), `servers/rendering/renderer_rd/storage_rd/render_scene_data_rd.*`, `servers/rendering/fellow_settings.*` · Check:
rough spheres and a floor (no specular) under a sized omni light on lavapipe, a far and a near light, against 512
isotropic point lights spread uniformly through the light's ball; the regression suite's `soft_lights`

## Problem

Decision 0453 found stock's size term A (1 − the cosine of a sized light's angular radius) added to N·H. It is added to
N·L too (`NdotL = min(A + dot(N, L), 1)`), for diffuse light and everything that uses N·L, at every angle. A sphere
above a surface's horizon lights it as a point at its centre does, N·L (a uniform ball of light, by the same argument as
Newton's shell theorem); only where the sphere crosses the horizon does its size matter. Stock's term brightens
everything a sized light reaches, by A: where the light is near, by a fifth and more (a light of radius 0.42 m 1 m away:
A = 0.08, against N·L = 0.5 at 60 degrees).

## Change

`rendering/fellow/lights/sphere_light_diffuse` (on): for an omni or spot light with a size, N·L as Unreal Engine's
sphere lights (`SphereHorizonCosWrap`): N·L where the sphere is above the horizon (N·L ≥ sin θ), across the horizon a
Hermite spline from 0 at −sin θ to sin θ with slope 1 at the top. Everything that uses N·L in `light_compute()` takes it
(diffuse, the transmittance, the specular's N·L factor). Directional lights unchanged (their A is tiny).

## Measurements

Lavapipe, 960 × 540, linear tonemapping, no shadows and no specular, four rough spheres and a rough floor: the error
against the reference over the lit pixels (mean |error|, the mean signed error relative to the reference, the 99th
percentile of |error|). The reference: 512 isotropic omni lights uniformly through the light's ball (a radius and a
direction decorrelated; a first reference whose radii followed its directions' index leaned to one side and was
redone), each 1/512 of the energy.

| | point (no size) | stock, sized | **sphere diffuse** |
|---|---|---|---|
| the light 2.2-2.8 m from the spheres, radius 0.4 m | 0.12 · −0.4 % · 1 | 0.35 · +0.8 % · 3 | **0.13 · −0.0 % · 3** |
| the light 1.2-1.9 m from the spheres, 1.3 m above the floor, radius 0.6 m | 0.73 · −1.6 % · 24 | 2.18 · +3.5 % · 18 | **0.70 · −0.2 % · 15** |

The sphere's diffuse as bright as the reference (stock's 0.8-3.5 % too bright, everywhere), the error a third of stock's;
the point light's terminator is hard (its 99th percentile 24). Where the light crosses a sphere's horizon the reference
is darker than the spline (a ball of isotropic points is denser at its centre than a sphere light's uniform disk): the
largest errors left are there.

The regression suite: `soft_lights` 0.37 levels darker on average (at most 13) — blessed in `base` and `sun_disk`;
`sphere_off` (decisions 0453 and 0456 off) still matches `stock_soft` exactly.

## Decision

KEEP, on: a sized light no longer brightens everything it reaches; its size shows where it should, across the horizon.

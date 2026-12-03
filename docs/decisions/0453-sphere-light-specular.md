# 0453 — The highlights of sized omni and spot lights as a sphere light's

Status: **KEEP** (`rendering/fellow/lights/sphere_light_specular`, on, read every frame; changes the image; off with
FellowEngine or its lights disabled: stock's) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/scene_forward_lights_inc.glsl` (`fellow_sphere_light_D()`, `light_compute()`),
`scene_data_inc.glsl` (bit 20), `servers/rendering/renderer_rd/storage_rd/render_scene_data_rd.*`,
`servers/rendering/fellow_settings.*` · Check: glossy spheres (roughness 0.03, 0.1, 0.3, 0.7) under a sized omni light on
lavapipe, against a reference of 256 point lights spread over the light's disk; the regression suite's `soft_lights`

## Problem

The osteria's chandelier given its size (decision 0432, milestone 301: the RTX's frames, job m303a) turned the glass
bottles behind the counter into rows of saturated white bars (`docs/showcase/osteria_m290.jpg` showed them too). Godot
gives an omni or spot light with a size (`Light3D.light_size`) a term A = 1 − cos θ, θ the light's angular radius from
the point (atan(size / distance): the size is the light's radius), and adds it to N·L, L·H and N·H. For the highlight
that means N·H reaches 1 wherever the half vector lies within about θ of the normal: a glossy surface's peak of the GGX
distribution, 1 / (π α²) — 3 900 at roughness 0.1 — spread over the whole of the light's reflection. The light's
reflection is the right shape, but its brightness is the peak of a point light's lobe, many times the light's radiance:
white disks on glossy spheres, white bars on bottles, at 1.7-2.2 times the energy of the point light's highlight.

## Change

`rendering/fellow/lights/sphere_light_specular` (on): for an omni or spot light with a size, the specular lobe as
Unreal Engine's sphere lights (Karis, "Real Shading in Unreal Engine 4", 2013; the energy term of its later shading
code):

* the representative point: the direction within the light's angular radius closest to the reflection vector (the
  light's centre at unit distance, its radius tan θ; the point of that sphere nearest the reflection ray), and its half
  vector for the distribution and the Fresnel term;
* the distribution normalized for the light's disk: D(α) at that half vector times α² / α'², α'² = α² + sin θ (3α +
  sin θ) / (4 (V·H + 0.001)) — on the reflection, D is the widened lobe's peak, which with the visibility term gives
  the light's radiance times the Fresnel term: the reflected disk at the light's own brightness.

The distribution is evaluated in full precision there (1 − N·H² from the cross product). The diffuse term, N·L's wrap by
A, the visibility term, clearcoat, anisotropic materials and directional lights (the sun's angular size) are left as
stock has them. A few more operations, for sized positional lights only.

## Measurements

Lavapipe, 960 × 540, linear tonemapping, no shadows (the reference's lights cannot share one), a sized omni light
(radius 0.4 m, 2-2.5 m from the spheres) against a reference of 256 point lights on its disk facing the spheres (a
Fibonacci spiral, uniform by area, each 1/256 of the energy). Each sphere's crop: the highlight's energy (its sum over the
background), its peak, its area over half the peak, the mean error against the reference:

| roughness | point light | stock, sized | **sphere light** | reference |
|---|---|---|---|---|
| 0.03 | 24 018 · 207 · 1 px · 0.46 | 60 997 · 251 · 143 px · 3.32 | **29 350 · 145 · 43 px · 0.39** | 28 014 · 251 (clipped) · 19 px |
| 0.1 | 39 463 · 248 · 5 px · 0.80 | 89 809 · 248 · 204 px · 4.55 | **45 379 · 134 · 72 px · 0.35** | 45 002 · 149 · 59 px |
| 0.3 | 57 615 · 170 · 46 px · 0.47 | 99 315 · 181 · 287 px · 4.17 | **58 277 · 84 · 209 px · 0.56** | 58 624 · 111 · 124 px |
| 0.7 | 45 038 · 22 · 1 984 px · 0.12 | 49 467 · 23 · 2 145 px · 0.58 | **41 097 · 18 · 2 386 px · 0.56** | 44 667 · 21 · 2 227 px |

The glossy highlights' energy within 1-5 % of the reference (stock: 1.7-2.2 times), their error 8-13 times smaller; the
disk somewhat wider and dimmer than the reference's at 0.1-0.3 (the energy term's widening is an approximation); rough
surfaces 8 % dimmer (stock 11 % brighter, the point light 1 % off). The distribution in full precision changed nothing
on lavapipe (it computes in full precision anyway); it is for GPUs that compute half in half.

The regression suite: `soft_lights` (rough materials under two sized omni lights and a sized spot light) 0.8 levels
darker on average, at most 11 levels — the rough highlights' extra energy gone; blessed. Its stock picture is kept in a
group of its own (`stock_soft`, FellowEngine off), and `sphere_off` (this setting off) must match it exactly: the other
default options leave stock's sized lights alone. Every other scene exact (none has a sized light).

## Decision

KEEP, on: a sized light's highlight is the light's reflection at the light's brightness, where stock spread a point
light's peak over it. Not done: anisotropic lobes. Decision 0455 (milestone 304) gives the clearcoat lobe the same (on,
under this setting) and the sun's disk as an option (off).

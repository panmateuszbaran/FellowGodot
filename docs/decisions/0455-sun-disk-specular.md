# 0455 — The sun's highlight as its disk's; decision 0453's lobe for clearcoat

Status: **KEEP as an option, off** (`rendering/fellow/lights/sun_disk_specular`, read every frame; changes the image) ·
clearcoat: part of decision 0453's `lights/sphere_light_specular` (on) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/scene_forward_lights_inc.glsl` (`fellow_light_disk_cos()`,
`fellow_sphere_light_D()`, `light_compute()`'s clearcoat), `scene_data_inc.glsl` (bit 21),
`servers/rendering/renderer_rd/storage_rd/render_scene_data_rd.*`, `servers/rendering/fellow_settings.*` · Check:
decision 0453's glossy spheres on lavapipe under a sun of 2.5 degrees against 256 omni lights on its disk 200 m away;
clearcoat spheres under a sized omni light against 256 point lights; the regression suite's `soft_lights` (now with a
glossy ball, a clearcoat ball and a soft-shadowed sun of 2.5 degrees) and its group `sun_disk`

## Problem

Decision 0453 left two lobes with stock's size term added to N·H: the sun's (a directional light with an angular
distance — the term reaches the shading only when it casts soft shadows) and clearcoat's (`ccNdotH`, for sized lights
and the sun alike). The showcase's sun has 2.5 degrees (its wet streets in the rain are glossy), five benchmark scenes
0.5.

## Change

* Clearcoat: under `lights/sphere_light_specular` (on) a sized omni or spot light's clearcoat lobe is decision 0453's
  sphere lobe too, with the clearcoat's own alpha; its Fresnel term as stock's.
* `rendering/fellow/lights/sun_disk_specular` (off): the sun's base and clearcoat lobes as its disk's — the same
  function, the light at infinity. Godot passes the sun's A as 1 − cos(angular distance), but its class reference gives
  the angular distance as the sun's angular size (0.5 for the Sun seen from the Earth): the disk's radius is half of it,
  cos(x / 2) = sqrt(1 − A / 2).

## Measurements

Lavapipe, 960 × 540, the energy of each sphere's highlight over the background, its area over half its peak, and the
mean error against the reference (in the sphere's disk):

| sun, 2.5 degrees | point (0 degrees) | stock | **disk** | reference |
|---|---|---|---|---|
| roughness 0.03 | 21 451 · 2 px · 0.05 | 24 868 · 14 px · 0.68 | **21 407 · 2 px · 0.10** | 21 523 · 2 px |
| 0.1 | 24 746 · 9 px · 0.07 | 28 106 · 21 px · 0.65 | **23 999 · 9 px · 0.22** | 24 882 · 9 px |
| 0.3 | 44 120 · 63 px · 0.07 | 46 184 · 72 px · 0.41 | **43 599 · 77 px · 0.21** | 44 193 · 64 px |
| 0.7 | 59 498 · 1 897 px · 0.08 | 59 793 · 1 822 px · 0.08 | **58 813 · 1 875 px · 0.20** | 59 787 · 1 913 px |

| clearcoat (roughness), a sized omni light | stock | **sphere lobe** | reference |
|---|---|---|---|
| 0 | 84 513 · 143 px · 2.42 | **51 457 · 43 px · 0.33** | 49 998 · 12 px |
| 0.2 | 126 360 · 214 px · 3.35 | **78 718 · 83 px · 0.33** | 79 266 · 68 px |
| 0.5 | 148 315 · 260 px · 4.15 | **89 658 · 140 px · 0.43** | 90 170 · 90 px |
| 1 | 111 288 · 260 px · 1.95 | **82 557 · 207 px · 0.41** | 83 944 · 116 px |

Clearcoat as the base lobe in decision 0453: energy within 1-3 % (stock 1.3-1.7 times), the error 5-10 times smaller.
The sun's disk is small: stock's glossy glints 7-16 % too bright and wider, the disk's within 0.5-3.5 % and the right
size; but a point light (no angular size at all) is closer to the reference still, and on the rough sphere the disk's
lobe is a little further from it than stock's (0.20 against 0.08 levels). The mobile renderer compiles and draws both.
The regression suite: `soft_lights` re-blessed for its new glossy and clearcoat balls and its sun (stock, `sphere_off`
and `stock_soft` the same picture), `sun_disk` the option on: the glossy balls' sun glints smaller, 12 pixels over 2
levels.

## Decision

Clearcoat: KEEP, on (decision 0453's setting). The sun: KEEP as an option, off — at 2.5 degrees and less the sun's disk
is small against the lobes it changes, stock's error is small, and turning it on would change every scene with a
soft-shadowed sun (the showcase, five benchmark scenes) for glints a point light already draws better.

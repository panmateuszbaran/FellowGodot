# FellowEngine — milestone 419 report (Compatibility's environment BRDF: Forward+'s table)

Status: **FINAL** (2026-12-13). Branch `fellow/geometry`. Decision 0577. The cloud container; no GPU.

## What

After milestone 418 the water was the largest gap left on Compatibility outside GI: 6.8 levels from Forward+ with every
option, its far half up to 28 levels too bright. The water's debug views (roughness, Fresnel, the reflections' weight,
the refracted light) were the same on both renderers. Two things after them were not:

* **Godot's image-based specular light.** A plain black floor of roughness 0.3 under the same sky was 5.2 levels off,
  25-30 levels too bright towards the horizon. The cause was decision 0564's environment BRDF table. It integrated
  height-correlated Smith visibility, while Forward+'s table (`integrate_dfg.glsl`) integrates the separable
  Smith-Schlick term with `k = roughness² / 2`. Its 16 steps, linear in NdotV, also missed most of the fall towards
  grazing angles. At roughness 0.3 and NdotV 0.01 a dielectric reflected 0.42 of the light on Compatibility against
  0.31 on Forward+.
* **The water's screen-space reflections**, below (Next).

**The change (decision 0577).** The table now holds Forward+'s environment BRDF as Forward+ reads it: its integral at
its texel centres, rounded to half floats, read bilinearly, reproduced offline. Its 16 × 16 values sit at the squares
of `i / 15` in roughness and NdotV and are looked up by the square roots, so the steps crowd towards grazing angles and
smooth surfaces. Against Forward+'s lookup it is off by 0.0006 on average, the old table by 0.013, at most 0.04
against 0.26.

## Measurements

Compatibility with every option against Forward+ (lavapipe):

| scene | old table | **Forward+'s** |
|---|---:|---:|
| `glossy_horizon` (new: a black floor of roughness 0.25 to the horizon) | 4.89 | **1.22** |
| `water` | 6.79 | **5.94** |
| `water` without its screen-space reflections | 3.81 | **1.02** |

**The base scenes.** Of the 53 measured at milestone 417 (`rain` aside), 27 move closer to Forward+ and 9 further.
The closer ones include `vehicle_damage` 1.16 → 0.56, `vehicle` 0.90 → 0.49, `ripples` 0.31 → 0.20 and `probe_room`
0.60 → 0.50. The further ones move by 0.12 levels at most: the terrains, already darker than Forward+, `soft_lights`
and `lights`. The average goes from 3.13 to 3.07 levels.

In the groups without milestone 417's linear sky, `ripples` and `terrain` move 0.1 further: the brighter table offset
part of the sky's error there.

**Cost:** two square roots a fragment with the option; the same 256 values. Not measured, no GPU.

**The suite:** 218 of 219 scenes (3 new: `glossy_horizon` in `base`, `compatibility_multiscatter` and
`compatibility_linear_sky`; 48 re-blessed in the eight Compatibility groups with the option) identical to their goldens
and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation; the release template's 1 level off in 2.3
%); the release template's other pictures identical to the editor build's; no errors; 86 minutes.

## Next

* **The water's screen-space reflections on Compatibility**, the remaining 5.9 levels. With the environment's effects
  applied in the draws, Compatibility's screen texture holds tone-mapped sRGB values. The water linearizes them but
  cannot undo the tone mapping, so the reflected sky is tone-mapped twice. With a linear tone mapper the water is 0.35
  levels from Forward+.
* **GI on Compatibility**, the widest gap left (17-37 levels).

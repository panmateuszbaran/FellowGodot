# FellowEngine — milestone 433 report (the weather's noise from the ripple texture on Compatibility)

Status: **FINAL** (2026-12-15). Branch `fellow/geometry`. Decision 0591. The cloud container; no GPU.

## What

The weather on surfaces shapes puddles, drying patches, thin snow's patches and frost with a value noise. Forward+
reads it from the ripple texture's alpha, at a mip level chosen by the pixel's footprint, so far away it is blurred.
Compatibility computes the same noise and only lowers its contrast for the mip level (decision 0548): the variance is
right, but far away the pattern stays sharp. `snow_patches` was 1.36 levels from Forward+ with every Compatibility
option, almost all of it at the patches' edges in the distance.

Compatibility has had the ripple texture since milestone 393, with the noise in its alpha and its mip levels made.
Its pass was drawn only while it rained.

**The change (decision 0591):** `rendering/fellow/shading/compatibility_weather_noise`, off by default.
* The ripple pass is also drawn once for weather without rain.
* The shader reads the noise from the texture's alpha wherever the texture is there.

The sampler it uses was already reserved, so no extra texture unit is needed.

## Measurements

| scene, every Compatibility option | before | **after** |
|---|---:|---:|
| `snow_patches` | 1.36 | **0.57** |
| `snow`, `snow_tracks`, `ripples` | 0.16-0.30 | slightly closer |
| `rain` | 0.28 | 0.28 |

None further; 55 of 60 identical. The mean without the GI scenes went from 0.575 to 0.560.

**Cost:** not measured, no GPU. In a snow-only scene the ripple texture (0.7 MB) is drawn once. Each noise lookup is
one texture read instead of four hashes.

**The suite:** 290 of 291 scenes (5 new: the `compatibility_weather_noise` group) identical to their goldens and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the weather's
scenes in the other Compatibility groups included; the release template's pictures identical to the editor build's; no
errors; 92 minutes.

## Where Compatibility stands

Every option on, the base scenes' mean without GI went 1.17 (before milestone 423) → 0.737 (427) → 0.560 (433).
Still more than 1 level from Forward+:
* the four GI scenes (17-37): Compatibility has no GI;
* `screen_light` (2.0);
* `fire` (1.9) and `terrain_vt` (1.5): compute-only features;
* `soft_lights` (1.2);
* `glossy_horizon` (1.2);
* `materials` (1.2);
* `terrain_albedo`, `terrain`, `blades`, `terrain_holes` (about 1.0).

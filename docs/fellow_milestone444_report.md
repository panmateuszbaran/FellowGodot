# FellowEngine — milestone 444 report (Compatibility's sky radiance filtered as Forward+'s)

Status: **FINAL** (2026-12-16). Branch `fellow/geometry`. Decision 0602. The cloud container; no GPU.

## What

After milestone 443, `glossy_horizon` was one of Compatibility's larger gaps from Forward+ outside GI: 1.20 levels, up
to 9 levels brighter just below the horizon. The scene is a black floor of roughness 0.25 reaching to the horizon under a
procedural sky. As a mirror (roughness 0) the same floor was within 0.27 levels, so the sky's radiance matched and its
blurred levels did not.

Two differences in how Compatibility makes those levels, both in stock Godot 4.7.2:
* **The roughness of each level.** The scene reads a roughness *r* at level √*r* × 5. Stock filters level *i* for
  roughness (*i* / (levels − 1))², which is (*i* / 5)² only for a 128 sky. At the default 256 it is (*i* / 6)². Every
  reflection of the sky was read from a level filtered for 0.69 times its roughness: sharper. The sky's ambient light
  (level 5) came from roughness 0.69 instead of 1.
* **The samples.** Forward+ takes 64 samples a texel (128 at roughness 1), each from the source level its solid angle
  covers. Stock takes 8 to 32 on the large levels, from sharper source levels plus a bias of 1 to 4 levels, in another
  frame.

**The change (decision 0602):** with `rendering/fellow/shading/compatibility_sky_radiance`, the sky's levels are
filtered as Forward+ filters its layers: level *i* for roughness (*i* / 5)², with Forward+'s samples. Reflection probes
are unchanged.

Three experiments on `glossy_horizon` (not kept):

| change | levels from Forward+ (max) |
|---|---:|
| none | 1.20 (11) |
| each level for the roughness the scene reads it at | 0.38 (4) |
| 8 levels, as Forward+ has | 0.50 (4) |
| each level for its roughness, Forward+'s samples | **0.18 (1)** |

## Measurements

Compatibility with every option, levels from Forward+:

| scene | before | **after** |
|---|---:|---:|
| `glossy_horizon` | 1.20 | **0.18** |
| `weathering` | 0.74 | **0.10** |
| `interiors` | 0.43 | **0.06** |
| `snow_patches` | 0.57 | **0.19** |
| `face` | 0.45 | **0.15** |
| `water` | 0.41 | **0.17** |
| `materials` | 1.18 | **0.86** |
| `geometry` | 0.74 | **0.48** |
| `sky_panorama` | 0.77 | **0.55** |
| `ripples` | 0.19 | 0.24 |
| `snow` | 0.29 | 0.36 |

* Of the 57 scenes outside GI, 36 come closer, 19 are unchanged (no sky in their light) and two go further.
* Compatibility's mean without the GI scenes went from 0.534 to **0.409**. 51 of the 61 scenes are now within a level of
  Forward+ (47), 43 within half a level (37).
* `ripples` and `snow` were too warm below the horizon and are now neutral, but 0.3 to 0.5 levels too bright.
* **Cost** (not measured, no GPU here): the filter runs when the sky changes. For a 256 sky it reads its source about 8.4
  million times, five times stock's 1.6 million; Forward+ reads about 33.5 million.

* **The suite's Compatibility groups:** 70 of their 183 pictures changed, all in the 24 groups with the option; 56 came
  closer to Forward+'s golden of the same scene, 14 went further (in groups with only some of the options). They were
  re-blessed.

**The suite:** all 319 scenes identical to their goldens (70 pictures of the Compatibility groups re-blessed); the
release template's pictures identical to the editor build's but `gi_cover`'s, 1 level off in 2.1 % of its pixels
(SDFGI's known variation); no errors; 111 minutes.

## Next

* **Reflection probes on Compatibility.** They have their own mismatch: read at *r* × 7 (linear in the roughness) where
  Forward+ reads √*r* × 7, from levels filtered for (*i* / 6)². A roughness-0.25 surface reads a level filtered for
  about 0.085. `probe_room` is 0.41 levels from Forward+.
* Compatibility's largest gaps outside GI: `fire` (1.75, compute-only gas), `terrain_vt` (1.46), `blades_wind` (1.24),
  `soft_lights` (1.25), the terrains (1.0), `materials` (0.86), `glow_levels` (0.81).

# FellowEngine — milestone 443 report (Compatibility's area light textures as Forward+'s)

Status: **FINAL** (2026-12-16). Branch `fellow/geometry`. Decision 0601. The cloud container; no GPU.

## What

After milestone 442, `screen_light` was Compatibility's largest gap from Forward+ outside GI and compute-only features,
at 2.02 levels. The scene is a room lit by an AreaLight3D that shows a SubViewport's picture. On Compatibility the room
came out greener, with less of the picture's blue on the floor and walls.

Decision 0557 makes the texture's mip levels as the other renderers do: each level is the one above it, blurred by a
7 × 7 gaussian with the compute blur's weights. Four experiments rendered a still picture and read one level on both
renderers:

| level read | levels from Forward+ |
|---|---:|
| as the scene reads it | 2.28 |
| 0 (the texture as copied) | 0.47 |
| 2 | 0.10 |
| the smallest (7; the picture is 160 × 90) | 2.29 |

The difference was in the smallest levels, and two details of the compute version's arithmetic caused it:
* **The edge clamp.** The compute version loads texels in pairs, so a tap past the edge lands on one of the last two
  texels and keeps its parity. At a level two texels high (level 5, 5 × 2), the taps alternate between the two rows;
  Compatibility's clamp repeated the edge row.
* **The summing order.** The compute version sums each row first, then the rows.

**The change (decision 0601):** Compatibility's blur now uses that arithmetic exactly, as the Mobile renderer's raster
pass already does (decision 0595). This is a fix under the existing option,
`rendering/fellow/lights/compatibility_area_textures`. It costs nothing: the same 49 taps a texel, only when a
texture's levels are made.

A second idea was tried and not kept: darkening taps at the texture's edge, as the other renderers' atlas pads each
texture with transparent black. No measurement moved by a thousandth of a level.

## Measurements

Compatibility with every option, levels from Forward+:

| scene | before | **after** |
|---|---:|---:|
| `screen_light` | 2.02 | **0.04** |

* `screen_light` is the only base scene with an area light, and the pass runs only for area textures. The other 60
  scenes do not change.
* Compatibility's mean without the GI scenes went from 0.569 to 0.534; 47 of the 61 scenes are now within a level of
  Forward+.
* Of the 183 pictures in the suite's Compatibility groups, only the three of `screen_light` changed. They were
  re-blessed.

**The suite:** 318 of 319 scenes identical to their goldens (the three `screen_light` pictures of the Compatibility
groups re-blessed) and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation, in its release picture
of `sdfgi_gather` too); every other picture unchanged; the release template's other pictures identical to the editor
build's; no errors; 113 minutes.

## Next

Compatibility's largest gaps outside GI:
* `fire` (1.91): compute-only gas.
* `terrain_vt` (1.51): the compute-only virtual texture.
* `blades_wind` (1.41).
* `soft_lights` (1.25).
* `glossy_horizon` (1.20): a band at the horizon and rings.
* `materials` (1.18), the terrains (1.0-1.1).
* `glow_levels` (0.81), `sky_panorama` (0.77).
* `decals` (0.36): the thin lines along the edges.

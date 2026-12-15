# 0592 — the wind, the pushers and the trampling on Compatibility's grass blades

Status: **KEEP** (the kind's blades, as on the other renderers) · Branch `fellow/geometry` · Code:
* `drivers/gles3/shaders/scene.glsl`: the wind's displacement also for `skip_vertex_transform` materials with
  `render_mode fellow_wind`;
* `modules/fellow_world/fellow_terrain_3d.cpp`: the blades' shader takes the wind's render mode, its `WIND_HEIGHT` and
  `WIND_BEND`.

Check: `blades_wind` (new) in the regression suite's `base`, `compatibility` and `compatibility_blades` groups.

## Problem

Milestone 429 (decision 0587) drew the terrain's grass blades on Compatibility. They stood still: the scene's
`FellowWind3D` (decision 0423), `FellowFoliagePusher3D` (decision 0515) and the trampling (decision 0520) bend them on
Forward+ and Mobile.

Compatibility's scene shader has the wind's plant bending (`fellow_wind_offset()`, milestone 365), which also pushes and
tramples. It is skipped for materials with `skip_vertex_transform`, and the blades' shader places its vertices in view
space itself. Its shader language has no access to the wind's state.

## Change

No option: the blades bend where the wind blows, as on the other renderers.

* **The scene shader.** A material with both `skip_vertex_transform` and `render_mode fellow_wind` gets the wind on
  Compatibility.
  * The plant's local point is the material's view-space vertex taken back through the model view matrix.
  * Its world normal comes through the inverse view matrix.
  * The displacement and the normal's tilt are added in view space, as they are added after the transform otherwise.

  Without wind, pushers or trampling nothing is computed, as before. Only FellowEngine's own render mode is affected, and
  no other material uses both.
* **The blades' shader** takes `fellow_wind`, `WIND_HEIGHT` (the kind's blade height, in the tuft's space) and
  `WIND_BEND` (`strand_bend`). Each tuft bends as one of the wind's plants: the gust and phase at its root, each point by
  its height in the tuft.

  Forward+'s rasterizer gives each blade its own phase offset, sway frequency (from its height) and push (at its own
  root). Here a tuft sways together.

## Measurements

`blades_wind` (new): `blades` in a 10 m/s wind (FellowWind3D's clock the suite's fixed frames), against Forward+'s golden
(lavapipe), 512 × 288, levels mean (pixels more than 16 levels off):

| Compatibility | still (before) | **swaying** |
|---|---:|---:|
| every option (decision 0591's set) | 1.508 | **1.414** |
| `compatibility_blades`' options | 1.850 (5 827) | **1.780** (5 475) |
| stock | 19.08 | 19.06 |

The blades lean downwind as Forward+'s do. They move less: the wind changes Compatibility's picture by 0.48 levels and
Forward+'s by 0.79. Part of that gap is each Forward+ blade swaying on its own, part the blending (decision 0588).

`blades` (no wind) is unchanged on every renderer. No GPU here, so the cost is counted, not measured: in a wind, a
blade's vertex takes `fellow_wind_offset()` and a 4 × 4 matrix inverse.

The suite: 293 of 294 scenes (3 new: `blades_wind` in the `base`, `compatibility` and `compatibility_blades` groups)
identical to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other
picture unchanged, `blades` on every renderer included; the release template's pictures identical to the editor build's;
no errors; 111 minutes (two measurement runs beside it).

## Decision

KEEP.

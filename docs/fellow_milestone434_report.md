# FellowEngine — milestone 434 report (the wind on Compatibility's grass blades)

Status: **FINAL** (2026-12-15). Branch `fellow/geometry`. Decision 0592. The cloud container; no GPU.

## What

Milestone 429 brought the terrain's grass blades to Compatibility, but they stood still. On Forward+ and Mobile the
scene's FellowWind3D sways them, FellowFoliagePusher3D pushes them aside and the trampling flattens them.

Compatibility's scene shader already bends the wind's plants, including the pushing and the trampling. It skipped
materials that place their own vertices (`skip_vertex_transform`), and the blades' shader is one of them.

**The change (decision 0592).**
* The scene shader applies the wind to materials with both `skip_vertex_transform` and `render_mode fellow_wind`. It
  takes their view-space vertex back into the plant's own space, then adds the displacement in view space.
* The blades' shader uses the wind's render mode, so each tuft bends as one plant: the gust and phase at its root, each
  point by its height.

No option: the blades bend where the wind blows.

## Measurements

New scene `blades_wind`: `blades` in a 10 m/s wind.

| `blades_wind`, levels from Forward+ | blades still | **swaying** |
|---|---:|---:|
| every Compatibility option | 1.51 | **1.41** |
| `compatibility_blades`' options | 1.85 | **1.78** |

The blades lean downwind as on Forward+, but sway less: on Forward+ each blade has its own phase and frequency, while
here each tuft moves as one. `blades` without wind is unchanged on every renderer.

**Cost:** not measured, no GPU. In a wind, each blade vertex adds the wind function and a matrix inverse.

**The suite:** 293 of 294 scenes (3 new: `blades_wind` in the `base`, `compatibility` and `compatibility_blades` groups)
identical to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other
picture unchanged, `blades` on every renderer included; the release template's pictures identical to the editor build's;
no errors; 111 minutes (two measurement runs beside it).

## Next

* Each blade's own phase and frequency on Compatibility, if the shading language gets the wind's state.
* Two Compatibility gaps whose causes are known but not fixed:
  * `screen_light` (2.0): the area light texture's lookup;
  * `soft_lights` (1.2): the soft shadows' per-pixel noise.

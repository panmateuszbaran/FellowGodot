# 0571 — the light grid on the Compatibility renderer: every light in view

Status: **KEEP** (`lights/compatibility_light_grid`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`: the lights kept (`_setup_lights`), the grid built
  (`_fellow_light_grid_update`), each object's lists and shadowed passes (`_fill_render_list`), the draw's choice and
  its texture units (`_render_list_template`);
* `drivers/gles3/shaders/scene.glsl`, `fellow_weather_block_inc.glsl`, `servers/rendering/fellow_compatibility_wind.h`:
  reading it;
* `drivers/gles3/storage/light_storage.h`, `material_storage.{h,cpp}`, `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_grid` and `compatibility_grid_units` groups, `many_lights`.

## Problem

Milestone 412 ran FellowBench's Lights Lab on Compatibility on the RTX: a street at night lit by 240 omni and spot
lights. With every Compatibility option on, its pictures were nearly black, 99 levels from Forward+'s. Stock's
Compatibility renderer has two limits there:
* **32 lights of each kind a frame** (`rendering/limits/opengl/max_renderable_lights`), the size of its light blocks.
  They are the first the scene's cull finds, not the nearest; the rest are not drawn.
* **8 lights of each kind an object** (`max_lights_per_object`). The cull chooses them among the first 32 touching the
  object, by distance to its centre. A long mesh, a road or a façade, gets lights halfway down it, not those near the
  camera. This also holds for lights with shadows, which are drawn in a pass each on the objects paired with them.

The suite's new `many_lights` is such a street: 128 omni and 32 spot lights over a 96 m road and two façades of one mesh
each, five lights with shadows, one lighting the second layer only. Compatibility with every option: 62.9 levels from
Forward+.

## Change

`rendering/fellow/lights/compatibility_light_grid` (off, start-up). With it, Forward+'s approach in Compatibility's
means: the frame's lights in textures and a grid of the screen, read per pixel.

**Which lights.**
* `_setup_lights` keeps every omni and spot light in view (stock's distance fade still applies). The blocks take the
  nearest 32 of each kind, which the volumetric fog, each object's own list and the shadowed passes read.
* The grid takes every one without a shadow this frame, up to 1,024: those in the blocks, and those beyond them, drawn
  without their shadows (as Forward+ draws the lights its shadow atlas cannot hold).
* Lights baked static, and lights lighting only some layers, stay with each object's list (stock's cull applies the
  lightmap and the layers there).

**The grid.** Each light's range as a sphere in view space (a spot light's too). The lights sorted by their centre's
depth; their data, as in the blocks, in an RGBA32F texture, seven texels a light. The screen cut into tiles of about 32
pixels, each a bit mask of the lights whose sphere's projected box reaches it; 128 depth bins over log2 of the depth up
to the farthest light's reach, each with the first and last light whose depth reaches it. The masks and the bins in an
R32UI texture. Both on two units of FellowEngine's above the stages' own (decision 0547).

**The shader.** A lit material's base pass, lit per pixel, finds its tile and its depth bin, and evaluates the lights of
the tile's mask within the bin's range, as `light_process_omni()` and `light_process_spot()` evaluate a light of the
blocks: the same terms, its projector too. GLSL ES 3.00 has no `findLSB()`; the lowest bit is `m & (~m + 1)`, its index
its float's `log2`. The draw's own lists then hold only the lights not in the grid. A draw where the textures and
stock's
samplers do not leave two units of the fragment stage draws as stock, from its lists (the grid counted first among
FellowEngine's samplers, before the weather, the projectors, the light function and the decals).

**Shadowed lights.** A light with a shadow this frame lights, in its pass, every object whose box its range reaches, not
the objects the cull paired it with.

## Measurements

Compatibility with every option (`compatibility_all`'s) against Forward+'s golden, lavapipe:

| scene | without the grid | **with it** |
|---|---:|---:|
| `many_lights` | 62.903 (129 293 pixels over 16) | **0.175** (0) |
| `lights` | 1.857 (802) | **1.785** (394) |
| `soft_lights`, `spot_shadows`, `ies_lights`, `materials`, `shadows` | identical | identical |

`lights` differs only in its reflection probe's faces: a probe that renders no shadows (the default) drew a shadowed
light's pass with the shadow index the light kept from the camera's render; with the grid the light is drawn without a
shadow there, as on Forward+. The probe's render without the grid gives the old picture exactly.

At 16 texture units (`compatibility_grid_units`) the same pictures.

On the RTX (NVIDIA's OpenGL 3.3, a Windows build): the suite's 89 Compatibility pictures (`compatibility_grid`'s and
`many_lights` new) within 1.81 levels of the
cloud's, no errors. `many_lights` on the RTX: 62.88 levels from the RTX's own Forward+ picture without the grid, 0.22
with it (0.12 from the cloud's).

Cost on the RTX at 1080p (FellowBench, every other Compatibility option on): the Lights Lab (240 lights) 1.085 →
2.739 ms of GPU time, against Forward+'s 2.324, its four views 2.1-2.5 levels from Forward+'s at 720p (34-99 without
the grid); the PBR Lab 1.475 → 1.544 ms, its pictures unchanged; the Blend Lab unchanged.

The suite: 191 scenes (11 new: `many_lights` in `base` and `compatibility_all`, the groups `compatibility_grid` and
`compatibility_grid_units`), 189 identical to their goldens and `gi_cover` 1 level off in 0.08-0.1 % of its pixels in
`base` and `sdfgi_gather` (SDFGI's known variation); the release template's pictures identical to the editor build's; no
errors; 67 minutes.

## Decision

KEEP, off by default as the other Compatibility options.

Rejected:
* **Raising `max_renderable_lights` and `max_lights_per_object`.** Stock's settings already allow it, up to the uniform
  block's size (128 lights in WebGL's 16 KiB). An object still gets its lights by its centre, and each draw loops over
  its list.
* **The shadowed lights in the grid.** Compatibility samples a positional light's shadow from a texture of its own (a
  cube map or the 2D map): a base pass could only take a fixed few, each on a unit of its own.

# 0560 — decals on the Compatibility renderer

Status: **KEEP** (`shading/compatibility_decals`, off, start-up) · Branch `fellow/geometry` · Code:
`drivers/gles3/storage/texture_storage.{h,cpp}` (decals and their instances), `drivers/gles3/storage/utilities.cpp`,
`drivers/gles3/effects/fellow_projectors.{h,cpp}` (two decal kinds), `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`,
`drivers/gles3/shaders/scene.glsl` (`FELLOW_DECALS`), `drivers/gles3/shaders/fellow_weather_block_inc.glsl`,
`servers/rendering/fellow_compatibility_wind.h` · Check: the regression suite's new `decals` scene, the
`compatibility_decals` and `compatibility_decals_units` groups, `compatibility_all`

## Problem

Stock's Compatibility renderer has no decals. `decal_allocate()` returns no RID, every decal setter is empty and the
scene shader never reads one, so a Decal node draws nothing on the web or on older phones. Bullet holes, signs, dirt and
puddles all vanish there. In the suite, `lights`' ground decal and `light_function`'s decal of caustics were missing on
Compatibility.

## Change

`rendering/fellow/shading/compatibility_decals` (off, read at start-up: the scene asks the renderer once which
instances to pair with meshes). With it on:
* **The decals are kept.** The texture storage keeps decals and their instances as the RenderingDevice renderers keep
  them: size, textures, energies, modulate, cull mask, fades, distance fade, normal fade. The utilities know them: base
  type, freeing, dependencies.
* **The pairing.** The pair mask asks for decals. A mesh keeps the decals it touches, as the Mobile renderer does.
* **The textures.** Decals' textures go into two arrays of decision 0556's `FellowProjectors`:
  * **Albedo and emission** in an sRGB array, every texture copied decoded, as the other renderers' decal atlas is read
    through its sRGB view.
  * **Normal and ORM** in an RGBA8 array, as stored.
  * Both have the largest texture's side (a power of two up to 1024), mip levels by `glGenerateMipmap`, and the
    `rendering/textures/decals/filter`. Proxies are copied again with `decal_atlas/dynamic_textures`.
* **The view's decals.** Each render the scene renderer sets up the view's decals as `update_decal_buffer()` does:
  * **Which.** Those not faded out by distance, nearest first less their sorting offsets, at most 32.
  * **Their data.** The view-to-box transform in uv space, the normal basis, the normal and its fade, the modulate (in
    linear light, alpha faded), the emission (faded), the albedo mix, the fades and the four textures' layers. These are
    ten vectors each, in FellowEngine's block (`FellowCompatibilityWind::Block::decals`).
  * **Their index.** Each instance gets an index for the render.
* **A mesh's decals.** Each mesh's decals for the render (at most 8, in the view's order) go to the draw as uniforms.
* **The scene shader.** A lit material's colour passes get the specialization `FELLOW_DECALS` where the draw leaves two
  fragment-stage units (counted as for decisions 0548 and 0556-0558). The arrays are on the ninth and tenth units from
  the
  top. The shader applies the decals as the Mobile renderer's `scene_forward_mobile.glsl` does: after the material's
  code
  on its linear albedo, before the weather. It applies:
  * the cull mask against the draw's layers;
  * the box test and the upper and lower fades;
  * the normal fade;
  * albedo mixed by its alpha; the normal map (y flipped) into view space; ORM mixed; emission added.

  Mip levels come from the vertex's derivatives carried into the decal's space.

Off, decals stay stock's: no RID, silent setters. The scene shader is stock's.

## Measurements

The new `decals` scene: a round decal with albedo and a normal map of rings over a box's side, a square on a wall with
an
ORM band, an emission-only mark, two overlapping decals ordered by a sorting offset (the second modulated and faded by
the angle), and a decal whose cull mask leaves a box out. Compatibility on llvmpipe, with decisions 0552's and 0555's
options on, against Forward+'s golden on lavapipe:

| scene | without decals | with them |
|---|---:|---:|
| `decals` | 3.680 (8 586 pixels more than 16 off) | **0.728** (1 594) |
| `lights` | 8.397 | **7.392** (its ground decal) |
| `light_function` | 28.941 | 28.917 (its decal; the projectors are decision 0556's) |
| `lights`, every Compatibility option on | 5.290 | **4.646** |

* **What is left in `decals`** is at the decals' edges and in their normals' shading, within 1 level mean.
* **The groups.**
  * `compatibility_decals` holds `decals`, `lights` and `light_function`.
  * `compatibility_decals_units` holds them at 16 texture units: the same pictures.
  * `compatibility_all` now has the option too, and its `lights` golden is re-blessed.
* **The whole suite:** 160 scenes (`decals` in `base`, `compatibility_decals` and `compatibility_decals_units` new), 159
  identical, `gi_cover` 1 level off in 0.18 % of its pixels (its known variation), the units group's pictures identical
  to `compatibility_decals`', no errors; every other Compatibility group unchanged (the option off: no decal); 30
  minutes.
* **Cost.** Not measured: there is no GPU here.
  * The scene pairs decals with meshes.
  * Each render writes 160 bytes of FellowEngine's block per decal.
  * A draw with decals loops over at most 8 of them, with up to four array reads each.
  * The arrays are made when the textures change.

## Decision

KEEP, off as the other Compatibility options are.

Limits:
* at most 8 decals a mesh and 32 a view;
* textures at most 1024 wide in the arrays;
* lit materials only;
* a decal with neither albedo nor emission is skipped, as the other renderers skip it.

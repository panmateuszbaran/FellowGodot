# 0557 — area lights' textures on the Compatibility renderer

Status: **KEEP** (`lights/compatibility_area_textures`, off) · Branch `fellow/geometry` · Code:
`drivers/gles3/effects/fellow_projectors.{h,cpp}` (its area mode),
`drivers/gles3/shaders/effects/fellow_projectors.glsl`
(`mode_blur`), `drivers/gles3/shaders/area_lights_inc.glsl`, `drivers/gles3/shaders/scene.glsl`
(`FELLOW_AREA_TEXTURES`),
`drivers/gles3/storage/light_storage.cpp`, `drivers/gles3/storage/texture_storage.{h,cpp}` · Check: the regression
suite's `compatibility_area_textures` and `compatibility_area_textures_units` groups

## Problem

An AreaLight3D's texture (`area_texture`) colours its light by the part of the picture each surface faces. FellowEngine
uses it for a screen lighting a room with its own picture (decision 0472). The RenderingDevice renderers keep these
textures in their area light atlas, with blurred mip levels picked by the surface's distance and the light's size.

Stock's Compatibility renderer has no atlas, and its `light_area_set_texture()` is "not implemented". There the screen
lights the room white: `screen_light` was 57.9 levels mean from Forward+ on Compatibility in the m397 survey.

## Change

`rendering/fellow/lights/compatibility_area_textures` (off, read every frame). With it on:
* **The texture is kept.** The light storage keeps an area light's texture and counts it, as decision 0556 counts
  projectors. `light_area_get_texture()` returns it only with the option, as stock returns none.
* **A second texture array holds the textures.** Decision 0556's `FellowProjectors` runs in an area mode:
  * **Layer size.** A layer has the size the other renderers give the texture's place in their atlas: a power of two
    below 128, a multiple of 128 above, the largest texture's (at most 1024).
  * **Mip levels.** Up to 8, made as theirs are:
    * level 0 is the texture decoded to linear, texel by texel before the filtering, as their copy through its sRGB
      view;
    * each further level is the texture as stored, blurred level by level with their Gaussian (7 × 7 at the new
      level's texels, their weights), then decoded into the array, as their copy into the atlas decodes it.
  * **When copied.** When the textures change. With `area_light_atlas/dynamic_textures` (decision 0472, on by default),
    ViewportTextures and AnimatedTextures again for each view.
* **The scene shader reads it.** A lit material's colour pass gets the specialization `FELLOW_AREA_TEXTURES` when an
  area light of the render has a texture and the draw leaves a fragment-stage unit. The units are counted as for the
  weather and decision 0556's projectors, which come first. The array is on the seventh unit from the top
  (`texunit:-1031`). The light's layer + 1 and highest mip level go in the fourth components of its `area_width` and
  `area_height`, which are padding.
* **The colour.** `ltc_evaluate()` (the renderer's copy of the RenderingDevice renderers' file) works out the texture's
  colour as theirs does (`fetch_ltc_filtered_texture_with_form_factor()`): the form factor's point on the light, and a
  level from the surface's distance to it. The diffuse, specular, clear coat and toon terms take it where theirs do.

Off, nothing is made and the shader is stock's. The `* vec3(1.0)` factors in the area light's sums are exact.

## Measurements

Compatibility on llvmpipe, with decisions 0552's and 0555's options on, against Forward+'s golden on lavapipe:

| `screen_light` | levels mean | pixels more than 16 off | max |
|---|---:|---:|---:|
| without the textures | 57.851 | 79 296 | 159 |
| first version: mip levels left as stored | 33.667 | 79 227 | 82 |
| **with them** | **2.266** | **1 658** | 36 |

* **Without its texture** the scene's area light is 0.29 levels from Forward+'s, so the rest is the texture.
* **The first version's mip levels held the texture's stored values**, blurred, as the other renderers' blur chain does.
  Their copy into the atlas decodes each level (`copy_to_fb_rect`'s `p_linear`), which this version missed. Decoding
  them took the scene from 33.7 to 2.3 levels.
* **What is left** is a faint tint on the left wall (warmer here, bluer on Forward+). The edges of a place differ: here
  a layer clamps; there, a place's border in the atlas is cleared to black.
* **The suite.**
  * `compatibility_area_textures` holds `screen_light`.
  * `compatibility_area_textures_units` holds it at 16 texture units: the same picture.
  * Decision 0556's projector goldens are unchanged by the shared code's area mode.
* **The whole suite:** 145 scenes (`compatibility_area_textures` and `compatibility_area_textures_units` new), 143
  identical, `gi_cover` 1 level off in 0.08 % and 0.10 % of its pixels in `base` and `sdfgi_gather` (its known
  variation), the units group's picture identical to `compatibility_area_textures`', no errors; decision 0556's
  projector groups and every other Compatibility group unchanged; 28 minutes.
* **Cost.** Not measured: there is no GPU here. A texture's copy is two passes into level 0, then two passes for each of
  its 7 further levels (each smaller by four). That happens when the textures change, and for each view for a
  ViewportTexture. Each lit fragment pays two array reads per textured area light and evaluation: diffuse, specular and
  clear coat.

## Decision

KEEP, off as decisions 0552, 0555 and 0556 are.

Rejected: **`glGenerateMipmap` for the mip levels.** A box filter is not the other renderers' Gaussian, and the area
light picks its level by the blur it needs.

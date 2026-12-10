# 0556 — light projectors on the Compatibility renderer

Status: **KEEP** (`lights/compatibility_projectors`, off) · Branch `fellow/geometry` · Code:
`drivers/gles3/effects/fellow_projectors.{h,cpp}`, `drivers/gles3/shaders/effects/fellow_projectors.glsl`,
`drivers/gles3/shaders/scene.glsl` (`FELLOW_PROJECTORS`), `drivers/gles3/rasterizer_scene_gles3.cpp`,
`drivers/gles3/storage/texture_storage.{h,cpp}` · Check: the regression suite's `compatibility_projectors` and
`compatibility_projectors_units` groups

## Problem

The m397 gap analysis found the scenes with light projectors far from Forward+ on Compatibility. `ies_lights` was 83.1
levels mean from Forward+, `ies_gi` 64.1, `ies_fog` 34.3, `light_function` 28.9. A light's projector
(`Light3D.light_projector`) is how FellowEngine draws:
* IES profiles (a `FellowIESTexture`, decision 0467);
* light functions (a ViewportTexture or an AnimatedTexture copied again each frame, decision 0471).

The RenderingDevice renderers keep projectors in their decal atlas. Stock's Compatibility renderer has none: its
`texture_add_to_decal_atlas()` is empty and its scene shader never reads a projector. On the web and on older phones an
IES downlight is a bare omni light, and a light function is ignored.

## Change

`rendering/fellow/lights/compatibility_projectors` (off, read every frame). With it on, the renderer:
* **Counts the projector textures.** The texture storage counts the textures lights use as projectors. A version number
  changes as one is added, removed, replaced or updated.
* **Copies them into a texture array.** At a scene's start, `FellowProjectors` copies each texture into its layer of an
  RGBA8 2D texture array, by a full-screen pass. The array has mip levels and the side of the largest projector, as a
  power of two from 16 to 512. A larger texture is averaged over up to 4 × 4 points of each layer texel. The textures
  are read through a sampler object, so their own cached filter state is left alone. The layers are copied when the set
  changes. With `decal_atlas/dynamic_textures` (decision 0471, on by default), proxies (ViewportTextures,
  AnimatedTextures)
  are copied again for each view. Reflection probes' faces do not trigger a copy.
* **Passes each light's layer.** An omni or spot light's layer + 1 and its +X (view space) go in its `area_width`,
  which those lights do not use. A spot light's cotangent of its angle goes in `area_height.x`. Stock's light structure
  is unchanged.
* **Reads the projector in the scene shader.** The specialization `FELLOW_PROJECTORS` is set on a lit material's colour
  pass when a light of the render has a projector and the draw leaves a fragment-stage texture unit. The units are
  counted as for the weather (decision 0548), which comes first. The array is on the sixth unit from the top of the
  combined range (`texunit:-1030`, decision 0547). The read:
  * **An omni light** reads its panorama by direction from the light (u round its Y from -Z, v from the nadir). The
    other
    renderers fold the panorama into a dual paraboloid. This shader reads the panorama itself at the same directions,
    with its u gradients taken across the seam.
  * **A spot light** reads its picture through its frustum, the shadow camera's: u along +X, v down +Y. The coordinates
    are clamped to the picture.
  * **Both** decode sRGB after filtering. The other renderers' atlas is read through an sRGB view, which decodes before.

Off, nothing is made and no shader reads a projector. The counting runs either way and changes no frame. Lights without
a
projector, vertex lighting and unshaded materials are as stock's.

## Measurements

Compatibility on llvmpipe, with decisions 0552's and 0555's options on, against Forward+'s goldens on lavapipe. Levels
mean (pixels more than 16 off):

| scene | without projectors | with |
|---|---:|---:|
| `ies_lights` | 83.076 (113 317) | **18.885** (64 697) |
| `light_function` | 28.941 (85 461) | **1.412** (2 477) |
| `ies_fog` | 34.281 (76 310) | **8.654** (17 174) |
| `ies_gi` | 64.097 (104 470) | **18.927** (74 176) |

* **Each light alone in `ies_lights`.** The scene was cut down to each of its lights, rendered on both renderers:
  * the wall-washer omni light without a shadow: 0.34 levels;
  * the two downlights, one with its shadow: 1.19;
  * the spot light with its shadow: 0.59.

  All four lights with their shadows off: **0.32** levels, 13 pixels more than 16 off.
* **What is left in `ies_lights`** is the second shadowed light's additive pass. Compatibility still blends it in sRGB:
  decision 0552 sums only the first in linear light. Without projectors the same scene is 27.4 levels apart for the same
  reason.
* **`light_function`.**
  * The SubViewport's caustics follow the spot light.
  * The omni light's AnimatedTexture switches frame after the array was made, and the switch shows.
  * What is left is the decal, which Compatibility does not draw.
* **`ies_fog`, `ies_gi`.** Their surfaces are lit as Forward+'s. Their fog and GI are not drawn on Compatibility.
* **The suite.** Group `compatibility_projectors` holds `ies_lights` and `light_function`. Group
  `compatibility_projectors_units` holds the same scenes at 16 texture units: the same pictures.
* **The whole suite:** 143 scenes (`compatibility_projectors` and `compatibility_projectors_units` new, four pictures),
  140 identical, `gi_cover` 1 level off in 0.08 % of its pixels (its known variation), the new units group's pictures
  identical to `compatibility_projectors`' (their goldens blessed from them), no errors; every other Compatibility group
  unchanged (the option off: stock's frame); 28 minutes.
* **Cost.** Not measured: there is no GPU here. Copying a projector is one full-screen pass into a layer of at most
  512 × 512, then mip levels for the whole array. That happens when the set changes, and for each view for a
  ViewportTexture or AnimatedTexture. Each lit fragment pays one array read per omni or spot light with a projector.

## Decision

KEEP, off as decisions 0552 and 0555 are: it changes the image of every Compatibility scene with projectors.

Rejected:
* **An atlas like the other renderers'.** It needs packing and a panorama-to-dual-paraboloid pass. An array is one
  texture with one layer per projector. A spot light's square picture and an omni light's 1:2 panorama both fit a square
  layer.
* **An sRGB array** (decode before filtering, as the other renderers). OpenGL ES always encodes a write to an sRGB
  attachment, desktop OpenGL only with `GL_FRAMEBUFFER_SRGB`. A copy pass would then need two paths.

# 0558 — the sun's light function on the Compatibility renderer

Status: **KEEP** (`lights/compatibility_light_function`, off) · Branch `fellow/geometry` · Code:
`drivers/gles3/effects/fellow_projectors.{h,cpp}` (its light function kind), `drivers/gles3/shaders/scene.glsl`
(`FELLOW_LIGHT_FUNCTION`), `drivers/gles3/shaders/fellow_weather_block_inc.glsl`,
`servers/rendering/fellow_compatibility_wind.h`, `drivers/gles3/rasterizer_scene_gles3.cpp`,
`drivers/gles3/storage/light_storage.{h,cpp}`, `drivers/gles3/storage/texture_storage.{h,cpp}` · Check: the regression
suite's `compatibility_light_function` and `compatibility_light_function_units` groups

## Problem

A `FellowLightFunction3D` under a DirectionalLight3D repeats a texture over the light's plane and multiplies it into
the light (decision 0473): a canopy's dappled shadow, clouds' shadows drifting over the ground. Forward+ and (decision
0479) Mobile draw it. On Compatibility the node's `fellow_light_set_function()` reached an empty default. `sun_function`
was 24.2 levels mean from Forward+ there: an even, unshaded sunlit floor.

## Change

`rendering/fellow/lights/compatibility_light_function` (off, read every frame). With it on:
* **The light storage keeps the light's function**: texture, tile size, scroll and strength. The texture is counted as
  decisions 0556 and 0557 count projectors and area textures.
* **The texture goes into an sRGB array.** Decision 0556's `FellowProjectors` has a third kind: an `SRGB8_ALPHA8`
  texture array of the textures' size, trilinear and repeating, with mip levels by `glGenerateMipmap`. The array is read
  as the other renderers read the texture, through `texture_get_rd_texture(…, true)`:
  * **Decoded, where the format has an sRGB view** (RGB8, RGBA8, the S3TC, BPTC, ETC2 and ASTC formats). The copy writes
    the decoded texture.
  * **As stored, where it has none** (L8, R8, RG8, the float formats: a NoiseTexture2D is L8). The copy writes the
    stored values.

  The write encodes them: OpenGL ES always encodes a write to an sRGB attachment; desktop OpenGL does with
  `GL_FRAMEBUFFER_SRGB`, enabled for the copy. The read then gives them back before filtering. Proxies are copied again
  for each view.
* **The plane goes into FellowEngine's block.** For the first directional light with a function, the scene renderer
  works out what the RenderingDevice renderers do: the plane's axes over the tile's size in view space, with the
  camera's place wrapped in doubles less the scroll. It also writes the light's index in this renderer's directional
  array, the strength and the texture's layer. These go into FellowEngine's block (`FellowCompatibilityWind::Block`'s
  new
  `light_function`), rewritten when they change.
* **The scene shader multiplies it in.** The specialization `FELLOW_LIGHT_FUNCTION` is set on a lit material's colour
  pass with directional lights, where a fragment-stage unit is left. The units are counted as for decisions 0548, 0556
  and 0557. The array is on the eighth unit from the top (`texunit:-1032`). The light function multiplies the light's
  colour, in the base pass and in the shadowed light's pass, as Forward+'s `fellow_lf` does.

Off, nothing is made. The stock lines' `* vec3(1.0)` is exact.

## Measurements

Compatibility on llvmpipe, with decisions 0552's and 0555's options on, against Forward+'s golden on lavapipe:

| `sun_function` | levels mean | pixels more than 16 off | max |
|---|---:|---:|---:|
| without the light function | 24.241 | 98 521 | 89 |
| the texture read directly, decoded after filtering | 18.733 | 101 259 | 61 |
| an sRGB array, every format decoded | 18.549 | 101 277 | 61 |
| **decoded only where the other renderers decode it** | **0.815** | **19** | 55 |

* **Without its light function** the scene is 0.74 levels from Forward+'s.
* **The first two versions drew the canopy darker, with more contrast.** They decoded the NoiseTexture2D as sRGB. The
  RenderingDevice renderers have no sRGB format for L8, so `texture_get_rd_texture(…, true)` gives them the stored
  values.
  Decoding as they do took the scene from 18.5 to 0.8 levels.
* **The suite.**
  * `compatibility_light_function` holds `sun_function`.
  * `compatibility_light_function_units` holds it at 16 texture units: the same picture.
  * Decisions 0556's and 0557's goldens are unchanged by the shared code.
* **The whole suite:** 147 scenes (`compatibility_light_function` and `compatibility_light_function_units` new), 146
  identical, `gi_cover` 1 level off in 0.08 % of its pixels (its known variation), the units group's picture identical
  to `compatibility_light_function`', no errors; decisions 0556's and 0557's groups and every other Compatibility group
  unchanged; 29 minutes.
* **Cost.** Not measured: there is no GPU here.
  * A copy of the texture and its mip levels when it changes.
  * A rewrite of 48 bytes of the block when the camera moves.
  * One array read per lit fragment of the light.

## Decision

KEEP, off as decisions 0552, 0555, 0556 and 0557 are.

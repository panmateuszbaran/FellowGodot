# 0547 — FellowEngine's samplers above a stage's texture units (Compatibility)

Status: **KEEP** · Branch `fellow/geometry` · Code: `drivers/gles3/storage/config.{h,cpp}`
(`max_combined_texture_image_units`, `fellow_texunit()`, `rendering/fellow/debug/gl_texture_units`),
`drivers/gles3/shader_gles3.{h,cpp}` (`FELLOW_TEXUNIT_COMBINED`), `drivers/gles3/shaders/scene.glsl` and
`rasterizer_scene_gles3.cpp` (the wind's two samplers) · Check: the regression suite's `compatibility/wind_textured`
and the new group `compatibility_units`

## Problem

The Compatibility renderer gives a sampler a texture unit in two ways:
* **Stock's own samplers** count down from the fragment stage's limit (`texunit:-2` is the limit less 2). They take up
  to ten units: the sky's radiance, the shadows, two for lightmaps, the screen's colour and depth, two reflection
  probes and the area lights' two tables.
* **A material's textures** count up from zero.

On a desktop GPU or llvmpipe the fragment stage has 32 units, so the two ranges never meet. WebGL 2 and most phones
have 16: stock's units are 5 to 14 and a material has 0 to 4 (six, while no lightmap, probe or area light is drawn).

The wind's plants on Compatibility (decision 0522, milestone 365) and their trampling (0525) added two samplers to the
vertex shader in stock's way, `-12` and `-13`. On a 16-unit device those are units 4 and 3: a material's fifth and
fourth textures. A StandardMaterial3D always has albedo, metallic and roughness textures; with a normal map and ambient
occlusion it has five. The renderer binds the wind's textures once per pass and each material's afterwards, so the
wind read the gust field from the AO texture and the trampling from the normal map. The plants barely bent. Nothing was
reported, and llvmpipe, with 32 units, could not show it.

Weather on surfaces on Compatibility, the next step (the m377 gap analysis), needs more samplers. Stock's way would put
them on units 2, 1 and 0, the first textures of every material.

## Change

* **FellowEngine's samplers count down from the top of the units both stages share.** That is
  `GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS`: at least 32 in OpenGL ES 3.0 and WebGL 2, 192 on llvmpipe. A sampler's unit
  may be any unit below it. A stage's own limit (16) counts the samplers it uses, not their numbers. So units 31 and
  30 on a WebGL device are above both stock's and any material's.
* **How a shader asks for one.** In a GLES3 shader, `texunit:-1025` is the top unit, `-1026` the next
  (`ShaderGLES3::FELLOW_TEXUNIT_COMBINED`). The renderer binds to `Config::fellow_texunit(1)`, `(2)` and so on.
* **The wind moves there.** The gusts are on the top unit, the trampling on the next.
* **A test switch.** `rendering/fellow/debug/gl_texture_units` (0, start-up) limits the Compatibility renderer's units
  to a web browser's or a phone's. With 16, each stage gets 16 and both together 32. Stock's units move down with it,
  as on such a device, so a desktop draws what the device would draw where units run short. The limits are printed
  with `--verbose`.

## Measurements

On llvmpipe (32 units a stage, 192 in all), seven stalks in the wind with a five-texture material (albedo, metallic,
roughness, normal, AO), against the same scene with the driver's units:

| 16 units | levels, mean | pixels more than 16 levels off | largest difference |
|---|---:|---:|---:|
| before (the wind on stock's `-12`, `-13`) | 3.806 | 6 525 | 209 |
| after | **0.000** | **0** | 0 |

* **What went wrong before.** The stalks stood almost straight: the gusts came from the AO texture's checker.
* **The scene is now in the suite.** `wind_textured` is that scene, joined to the `compatibility` group. The new group
  `compatibility_units` draws `meadow`, `lights`, `materials`, `geometry` and `wind_textured` with 16 units. Each must
  be identical to `compatibility`'s picture (`same_as`), and all five are.
* **The terrain does not fit.** `impostors` cannot join that group. Its FellowTerrain3D material has 22 samplers: four
  maps, and an albedo and a normal texture for each of nine layers, without the virtual texture. With 16 units they
  meet stock's units: the ground drew grey and unshadowed, 13.0 levels off. A real 16-unit device would refuse to link
  the shader. The terrain on the web is therefore out of reach until its layers come from texture arrays. That is
  noted for the next gap analysis, not changed here.
* **The whole suite:** 106 scenes (the five of `compatibility_units` and `compatibility/wind_textured` new), 105
  identical, `base/gi_cover` 1 level off in 0.08 % of its pixels, within its known tolerance; 26 minutes.

## Decision

KEEP. Units above a stage's limit are what OpenGL ES 3.0 and WebGL 2 specify. They are not checked on a phone's
driver: a driver that got them wrong would draw the wind as before, and nothing else.

Rejected:
* **Raising stock's reserve.** Counting FellowEngine's samplers down from `-12` and moving the material's limit would
  take units a material needs.
* **Fewer material textures for wind materials.** A wind material is often a plant with a normal map. It should not be
  the one material with a smaller budget.

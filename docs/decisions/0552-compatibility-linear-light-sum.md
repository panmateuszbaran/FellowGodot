# 0552 — the Compatibility renderer's first light summed in linear light

Status: **KEEP** (`lights/compatibility_linear_sum`, off) · Branch `fellow/geometry` · Code:
`drivers/gles3/shaders/scene.glsl` (`FELLOW_LINEAR_LIGHT_SUM`), `drivers/gles3/rasterizer_scene_gles3.cpp` (the
scene shader's global defines), `servers/rendering/fellow_settings.{h,cpp}` · Check: the regression suite's new group
`compatibility_linear`

## Problem

Since the m368 gap analysis, the Compatibility renderer has been seen to draw FellowEngine's scenes brighter than
Forward+:
23-31 % in the kit's scenes, and in this session's weather scenes the snow saturated to white where Forward+'s was light
grey. It was taken for stock's difference and left.

This milestone looked for the cause:
* **Simple scenes match.** A plane lit by a sun straight down or slanted, by a colour ambient, or by the sky, with
  linear or filmic tone mapping, with or without specular, draws the same pixel values on Forward+ and Compatibility
  (within 1 level).
* **One change parts them.** The sun's shadows on, with the sky's ambient light. `snow_patches` without its rain node
  draws 75 on Forward+, 82 on Compatibility without the sun's shadows, and 110 with them. Without the ambient light
  both draw 61.

The reason is in stock's scene shader. A draw's shadowed lights are additive passes. The first one is drawn in the
same pass as the base: the ambient light, the sky's reflections, the unshadowed lights and emission. The base part is
exposed, tone mapped and encoded to sRGB, the light's part likewise, and the two encoded values are added: "Tonemap
before writing as we are writing to an sRGB framebuffer". The sRGB curve is concave, so sRGB(a) + sRGB(b) is more than
sRGB(a + b), most where the two are alike. A sunlit scene with shadows and a sky, the common outdoor scene, is drawn
too bright. Further lights' passes blend into the framebuffer the same way, which a shader cannot change.

## Change

`rendering/fellow/lights/compatibility_linear_sum` (off, read at start-up) adds `FELLOW_LINEAR_LIGHT_SUM` to the scene
shader's global defines. In a pass with both the base and an additive light:
* the base keeps its fogged colour in linear light;
* the light's part, its fog's share removed as stock does, is added to it;
* the sum is exposed, tone mapped and encoded once.

Other passes are stock's. Off, the shader is stock's text. The frame is unchanged, as the suite's `compatibility`
goldens show.

## Measurements

Ten base scenes on Compatibility (llvmpipe) against Forward+'s goldens (lavapipe), levels mean (pixels more than 16
levels off):

| scene | stock | the option on |
|---|---:|---:|
| `snow_tracks` | 39.586 (147 028) | **0.155** (21) |
| `meadow` | 15.470 (92 521) | **4.570** (15 688) |
| `spot_shadows` | 13.245 (13 745) | **5.048** (13 139) |
| `snow_patches` | 31.939 (107 717) | **10.428** (22 477) |
| `rain` | 41.021 (116 463) | **15.615** (68 450) |
| `materials` | 48.839 (144 263) | **21.134** (80 139) |
| `shadows` | 27.581 (106 413) | **23.634** (106 324) |
| `ies_lights` | 100.861 (113 366) | **83.076** (113 317) |
| `lights` | 10.917 (62 179) | **10.655** (61 022) |
| `terrain` | 16.214 (104 762) | 25.549 (105 994) |

* **`snow_tracks`** is lit by one shadowed sun and a colour ambient. Its residue drops to 0.155 levels, so the
  brightness
  was this sum alone. The other scenes keep what Compatibility does not draw: `materials`' volumetric fog,
  `ies_lights`' IES profiles, `rain`'s rainbow, several shadowed lights in `lights` and `shadows`.
* **`terrain` gets worse**, and the cause is another error. FellowTerrain3D's material is already darker on
  Compatibility than on Forward+. Its shader works its albedo out in linear light, while Compatibility's scene shader
  takes a material's ALBEDO as sRGB and converts it again. Stock's bright sum had half hidden that. It is next.
* **The suite.** The new group `compatibility_linear` (`meadow`, `materials`, `rain`, `snow_patches`, `snow_tracks`,
  `spot_shadows`) has its own goldens. The whole suite: 128 scenes (the six of `compatibility_linear` new), 126
  identical, `gi_cover` 1 level off in 0.08 % of its pixels in `base` and 0.10 % in `sdfgi_gather`, within its known
  tolerance; Forward+, Mobile and the stock Compatibility groups unchanged; 30 minutes.

## Decision

KEEP, off by default as decision 0537's and 0545's renderer options are: it changes the image of every Compatibility
scene with a shadowed light. A project that wants Compatibility to look like its desktop build turns it on.

Not done: lights after the first. They are separate passes blended in the framebuffer, and summing them in linear
light needs a linear (float) colour buffer for the passes to add into, tone mapped afterwards.

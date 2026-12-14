# 0584 — Forward+'s glow on the Compatibility renderer

Status: **KEEP** (`post/compatibility_glow`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/effects/fellow_glow.{h,cpp}`, `drivers/gles3/shaders/effects/fellow_glow.glsl` (new): the levels;
* `drivers/gles3/shaders/effects/post.glsl`, `drivers/gles3/effects/post_effects.{h,cpp}`: their sum and blending;
* `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`: the environment's parameters, in place of stock's glow;
* `drivers/gles3/shaders/effects/SCsub`: the effect shaders' headers depend on the parent folder's includes;
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_glow` group.

## Problem

Forward+ makes the environment's glow in levels (`renderer_scene_render_rd.cpp`, `copy.glsl`'s `MODE_GAUSSIAN_GLOW`):
* Level 0 is at half the scene's size and each further level at half the one above.
* Each level is a 9-tap Gaussian of the level above, taken across a grid of bilinear samples at its own pixels.
* The first level reads the scene in linear light. It weighs each sample down by its luminance against fireflies and
  undoes that after the filter. It keeps what passes the HDR threshold (or the bloom), capped at the luminance cap.

The tone mapper sums the levels the environment weighs (`glow_levels/1` to `/7`), bicubic or bilinear by the project's
upscale mode, and applies the glow map. It blends the sum with the environment's blend mode in linear light, before
the tone mapping (soft light after it).

Stock Compatibility does something else (`glow.glsl`, `post.glsl`):
* it blurs the picture once with a dual filter, whatever the levels;
* its threshold compares sRGB-encoded values;
* it adds the result in that encoding with the screen blend, whatever the blend mode, without the glow map.

`materials`' green emissive ball (energy 4, levels 3 and 5) wears a wide halo on Forward+ and almost none on
Compatibility: 1.52 levels from Forward+ with every Compatibility option, about a fifth of it the halo.

## Change

`rendering/fellow/post/compatibility_glow` (off, read at start-up). When an environment's glow is on, in a view of its
own, the Compatibility renderer makes Forward+'s glow in place of stock's.

**The levels** (`FellowGlow`). The mip levels of one half-float texture (level 0 at half the internal size), as many as
the highest weighed level. Each level takes two passes at its size:
* **Across the rows**, into the same level of a second texture. Each pixel is 9 bilinear samples of the source at
  its row's pixel centres, the UV clamped to the edge pixels' centres as Forward+ clamps it.
  * Level 0 samples the scene. Its texels are decoded first: divided by the luminance multiplier (0.25 in a 10-bit
    target), decoded from sRGB, then filtered by hand, as Forward+ filters its linear buffer. Each sample is weighed
    down by its luminance.
  * Further levels sample the level above with the hardware's bilinear filter.
* **Down the columns**, into the level. Level 0 undoes the weighing, then applies the strength, the threshold or bloom
  and the cap. The scene's exposure is in it already: this renderer applies it in its draws.

The kernel is Forward+'s, (0.2024, 0.1790, 0.1240, 0.0672, 0.0285).

**The blending** (`post.glsl`'s `FELLOW_GLOW`). The post-processing pass decodes the scene first. It sums the weighed
levels, bicubic (Forward+'s B-spline) or bilinear by `rendering/environment/glow/upscale_mode`, times the intensity.
It applies the glow map, then blends:
* add, screen (against the environment's white) or replace before the tone mapping;
* mix (the mix's amount) before the tone mapping;
* soft light after it, the glow tone mapped too.

Stock's glow buffers are then neither made nor read. Without float colour targets (OpenGL ES without
`EXT_color_buffer_float`), or with several views, stock's glow stays.

**A stale build.** The effect shaders (`post.glsl`, `fellow_light_resolve.glsl` and others) include the parent folder's
`tonemap_inc.glsl`, which the shader builder copies into their generated headers. Their folder's SCsub made those headers
depend only on its own `*_inc.glsl`, so milestone 425's change to `tonemap_inc.glsl` did not rebuild them. Its builds
ran the post-processing and the light resolve with the approximate curves even with `compatibility_exact_srgb` on. The
SCsub now adds the parent's includes. The corrected measurements of decision 0583 are in that record; four of its
group's goldens are blessed again.

New scene `glow_levels`: two emissive objects on a dark ground. Its environment has soft light, levels 1, 2, 4 and 6
(0.5, 0.8, 1.0, 0.6), an intensity of 0.9, bloom 0.05, and a radial glow map at 0.7.

## Measurements

Every Compatibility option (decision 0583's included, built correctly), against Forward+'s goldens (lavapipe):

| scene | stock's glow | **Forward+'s** | pixels over 16 |
|---|---:|---:|---|
| `materials` (screen, levels 3 and 5) | 1.52 | **1.22** | 2 369 → 834 |
| `background_color` (screen) | 0.48 | **0.41** | 367 → 138 |
| `glow_levels` (soft light, four levels, a glow map) | 2.08 | **0.81** | 7 736 → 0 |

The other base scenes have no glow and are unchanged.
* `glow_levels`' rest is its ground's shading (1-3 levels).
* `materials`' rest is Forward+'s SSR, SSAO and SSIL, which Compatibility does not draw.

No GPU here, so the cost is counted, not measured. At 1080p with levels up to 5:
* two passes per level, 9 taps each;
* the first level 36 texel fetches per pixel at 960 × 540;
* the post-processing pass reads up to 7 levels, 4 taps each when bicubic.

Stock's dual filter takes 4 levels of 5-8 taps.

The suite: 263 of 264 scenes (4 new: the `compatibility_glow` group and `glow_levels` in the base group; 4 goldens of
`compatibility_exact_srgb` blessed again) identical to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels
(SDFGI's known variation); every other picture unchanged; the release template's pictures identical to the editor
build's; no errors; 86 minutes.

## Decision

KEEP, off as the other Compatibility options.

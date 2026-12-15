# 0588 — the Compatibility renderer's transparent pass blended in linear light

Status: **KEEP** (`shading/compatibility_linear_blending`, off) · Branch `fellow/geometry` · Code:
* `drivers/gles3/effects/fellow_linear_blend.{h,cpp}`, `drivers/gles3/shaders/effects/fellow_linear_blend.glsl`: the
  conversion and the resolve;
* `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`: the transparent pass's target and specialization;
* `drivers/gles3/shaders/fellow_untonemap_inc.glsl`: the inverse tone mappers, now shared with
  `fellow_hdr_screen.glsl` (decision 0578);
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_linear_blending` group.

## Problem

Decision 0587 drew the terrain's grass blades on Compatibility with the strand rasterizer's coverage at each pixel.
Its scene stayed 1.37 levels from Forward+. A variant with black blades showed why: the ground under Compatibility's
blades was darkened about twice as much as under Forward+'s, at every distance, with the same coverage.

The cause is how Compatibility draws its transparent pass. Each draw's light is exposed, tone mapped and encoded to sRGB
in the scene shader, then blended with the picture, which is encoded too. Blending in sRGB is not blending in light:
* a dark draw of coverage a over a light background darkens it by about 2.2 a in light, not a;
* a light draw brightens it less than it should.

Forward+ and Mobile blend into a half-float target in linear light and tone map afterwards. Decisions 0552 and 0559
sum Compatibility's opaque lights in linear light. Every transparent material still blended encoded colours: the
blades, the rain's streaks, particles, smoke, tinted glass.

## Change

`rendering/fellow/shading/compatibility_linear_blending` (off, read every frame). A frame qualifies when it has
transparent draws and the pass's framebuffer is a render target's whose colour is a texture: not a reflection probe's
face, a transparent background, multiview, MSAA or the window's own framebuffer, as decision 0559's accumulation.

When a frame qualifies, `FellowLinearBlend`:
1. **Converts the picture.** A full-screen pass decodes the picture as drawn so far and undoes the scene shader's tone
   mapping, with decision 0578's inverses (Linear, Reinhard, Filmic, ACES, AgX). The exposed light goes into a half-float
   target, and the same values into a second one kept as they are. The luminance multiplier is kept.
2. **Draws the pass there.** The target takes the picture's place as the framebuffer's colour attachment; the depth and
   stencil stay. The pass's draws get the specialization `FELLOW_LINEAR_OUTPUT` without `APPLY_TONEMAPPING`, so each
   writes its exposed light, neither tone mapped nor encoded. This is decision 0563's output for a reflection probe's
   faces. Further lights' passes add their light in light. Mix, add and multiply blend in linear light, as on Forward+.
3. **Resolves it.** The picture is attached again, and a full-screen pass tone maps and encodes the target into it.
   Where the target still equals its copy, no draw changed the pixel and the picture keeps its own value.

The screen and depth textures are copied before the pass, as before. Off, or in a frame without transparent draws,
nothing changes and the shader is stock's. Needs float colour targets (EXT_color_buffer_float on OpenGL ES).

## Measurements

Every base scene on Compatibility (llvmpipe) with every other Compatibility option, against Forward+'s goldens
(lavapipe), levels mean (pixels more than 16 levels off):

| scene | before | with this option |
|---|---:|---:|
| `rain` | 1.139 (3 726) | **0.281** (0) |
| `blades` | 1.367 (3 468) | **1.024** (2 151) |
| `destruction` | 0.404 (413) | **0.338** (23) |
| `materials` | 1.225 (835) | **1.175** (668) |

* **Closer: 4 scenes, further: none.** The mean without the GI scenes goes from 0.672 to 0.649.
* **`rain`**: the streaks are as bright as Forward+'s. Encoded, they had lost most of their light over the dark street.
* **`blades`**: with black blades, the ground's darkening is now 13-22 % more than Forward+'s at each distance (it was
  60-115 % more). The variant goes from 2.24 to 0.85 levels. What is left is mostly the band where the blades hand over
  to the meshes: Forward+ dithers them in, Compatibility switches them at its middle.
* **The others.** 54 of the 60 scenes are identical with and without the option. `refraction` and `water` move by at
  most 1 level, in the pixels their transparent draws cover: the round trip through the half-float target.

The suite's new `compatibility_linear_blending` group has `blades`, `rain`, `destruction`, `materials` and `refraction`
with every Compatibility option.

No GPU here, so the cost is counted, not measured. In a frame with transparent draws:
* two half-float targets of the picture's size (16 bytes a pixel);
* two full-screen passes, each a texel fetch or two and the inverse or forward tone mapping;
* the transparent draws write half floats instead of 8-bit colours.

The suite: 278 of 279 scenes (5 new: the `compatibility_linear_blending` group) identical to their goldens and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the HDR screen
texture's groups too (its inverse tone mappers moved into the shared include); the release template's pictures identical
to the editor build's (`gi_cover` the same 1 level); no errors; 89 minutes.

## Rejected

* **The whole scene in a half-float buffer, tone mapped afterwards, as Forward+ does.** It would blend every pass in
  light, the opaque lights included, but every consumer of the 3D picture assumes it is encoded: the screen copy, the
  glow, the light accumulation, the post pass, the 2D blit. Converting around the transparent pass changes one place.
* **Correcting the blades' alpha in their shader.** The error depends on the colours of the draw and of what is behind
  it, which the shader does not know, and every other transparent material has the same error.

## Decision

KEEP, off by default as the other Compatibility options are. It changes the image of every scene with transparent
materials.

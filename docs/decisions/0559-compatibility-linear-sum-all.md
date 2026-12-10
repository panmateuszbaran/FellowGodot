# 0559 — every light of Compatibility's opaque pass summed in linear light

Status: **KEEP** (`lights/compatibility_linear_sum_all`, off) · Branch `fellow/geometry` · Code:
`drivers/gles3/effects/fellow_light_accum.{h,cpp}`, `drivers/gles3/shaders/effects/fellow_light_resolve.glsl`,
`drivers/gles3/shaders/scene.glsl` (`FELLOW_LIGHT_ACCUM`), `drivers/gles3/rasterizer_scene_gles3.cpp` · Check: the
regression suite's `compatibility_all` group

## Problem

The Compatibility renderer draws an opaque draw's shadowed lights in passes:
* **The first pass** is the base pass with its first shadowed light.
* **Each further shadowed light** gets a pass of its own. That pass is exposed, tone mapped, encoded to sRGB and added
  to
  the picture by the blending.

Decision 0552 summed the first light with the base pass in linear light. Further lights still add encoded colours, and
sRGB(a) + sRGB(b) is brighter than sRGB(a + b). Where two shadowed lights overlap, the picture washes out. What
decisions 0552-0558 left of `ies_lights` (18.9 levels from Forward+) was its second shadowed light, and `soft_lights`
was 38.5 levels off.

## Change

`rendering/fellow/lights/compatibility_linear_sum_all` (off, read every frame; needs `lights/compatibility_linear_sum`).
A frame qualifies when an opaque draw has a light pass after its first. The opaque pass's framebuffer must be a render
target's: not a reflection probe's face, multiview, MSAA, a transparent background or the window's own framebuffer.

When a frame qualifies, `FellowLightAccum` attaches a half-float colour texture to the opaque pass's framebuffer as its
second colour attachment, cleared to zero. Every opaque draw gets the specialization `FELLOW_LIGHT_ACCUM`:
* **A base pass** writes the picture as stock does. The second attachment gets its light, exposed, before tone mapping,
  with alpha 0: the base, and with decision 0552 its first light.
* **A further light's pass** draws into the second attachment alone (`glDrawBuffers`). It writes its light, exposed,
  with alpha 1, and the additive blending sums them.
* **Overlapping draws.** A draw drawn later over a pixel writes its own base with alpha 0, so the pixel is only resolved
  for the draw that shows.

After the opaque pass the attachment is detached. A full-screen pass then tone maps and encodes the sum once, where the
alpha says further lights added theirs (alpha kept). Elsewhere the pass's own picture stays, unchanged.
* **Float colour targets.** The attachment needs them: EXT_color_buffer_float on OpenGL ES, as decision 0550's
  ripples.
* **Transparent materials** keep stock's sum.

Off, or in a frame without further light passes, nothing is attached and the shader is stock's. The suite's
`compatibility_linear` goldens are unchanged.

## Measurements

Compatibility on llvmpipe against Forward+'s goldens on lavapipe, levels mean (pixels more than 16 off). "Before" has
decisions 0552 and 0555 on (with 0556 for `ies_lights`):

| scene | before | with this option |
|---|---:|---:|
| `ies_lights` | 18.885 (64 697) | **0.343** (34) |
| `soft_lights` | 38.463 | **1.588** (3 752) |
| `pos_cache` | 7.910 | **0.707** |
| `lights` | 8.397 | **5.290** (26 859) |
| `spot_shadows` | 5.048 | 5.048 (one shadowed light a draw) |

* **`lights`.** The washed-out disc where the omni and spot lights overlap is gone. What is left is its decal and the
  light's fog, which Compatibility does not draw.
* **The other 44 base scenes are unchanged**: no draw in them has a second light pass.

**All 49 base scenes with every Compatibility option on** (decisions 0552, 0555-0559), against Forward+, levels mean.
"Before" is the m398 survey, with 0552 and 0555 only:

| how far | before | now |
|---|---:|---:|
| under 2 | 2 | **7** |
| under 6 | 12 | **19** |
| under 8 | 29 | **35** |
| under 12 | 34 | **40** |
| under 20 | 37 | **44** |

* **Now under 2:** `snow_tracks`, `ies_lights`, `pos_cache`, `sun_function`, `terrain_albedo`, `light_function`,
  `soft_lights`.
* **Still over 12** are what Compatibility does not draw: GI (`weather_gi` 43.0, `gi_cover` 29.0, `sun_gi` 21.5,
  `ies_gi` 17.0), volumetric fog (`sun_shafts` 25.7, `materials` 20.6) and the FFT water's waves (`water` 16.7). Also
  `rain` (15.4) and `ripples` (13.4), whose sky reflections differ.

**The suite.** Group `compatibility_all` has every option on: `lights`, `soft_lights`, `spot_shadows`, `ies_lights`,
`materials`, `shadows`.

**The whole suite:** 153 scenes (`compatibility_all`'s six new), 152 identical, `gi_cover` 1 level off in 0.08 % of its
pixels (its known variation), no errors; `compatibility_linear` and every other Compatibility group unchanged (the
option off, or no further light pass: stock's frame); 28 minutes.

**Cost.** Not measured: there is no GPU here. In a frame with further light passes, the opaque pass has:
* a second, half-float attachment (8 bytes a pixel);
* a second output for every opaque draw;
* one full-screen pass.

A frame without them pays nothing.

## Decision

KEEP, off as the other Compatibility options are.

**Turning these options on by default is the owner's call** (`linear_sum`, `default_material`, `projectors`,
`area_textures`, `light_function`, `linear_sum_all`). They change Compatibility's picture towards Forward+'s, at a cost
not yet measured on a phone or in a browser.

Rejected:
* **An sRGB render target**, whose blending would sum in linear light. It changes the render target every 2D and 3D pass
  shares.
* **Reading the picture back to undo its encoding.** Filmic, ACES and AgX tone mapping cannot be undone per channel.

# 0568 — the volumetric fog on the Compatibility renderer

Status: **KEEP** (`post/volumetric_fog/compatibility`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/effects/fellow_volumetric_fog.{h,cpp}`, `drivers/gles3/shaders/effects/fellow_volumetric_fog.glsl`: the
  volume;
* `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`: its parameters, the fog-only sky pass, the sampler's budget;
* `drivers/gles3/shaders/scene.glsl`, `sky.glsl`, `fellow_weather_block_inc.glsl`,
  `servers/rendering/fellow_compatibility_wind.h`: reading it;
* `drivers/gles3/effects/fellow_projectors.{h,cpp}`, `shaders/effects/fellow_projectors.glsl`: a light function's mip
  levels;
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_fog` group, `compatibility_all`.

## Problem

Stock Godot draws the environment's volumetric fog on Forward+ only. On Compatibility a scene built round it loses it
all: the background stays its colour and every object stays sharp. Milestone 403's survey left two of the widest gaps
to it, with every other Compatibility option on:
* `sun_shafts` (a sun's light function in the fog over a black background): 25.7 levels from Forward+;
* `materials` (the fog's haze over the sky and the scene): 14.6.

Forward+'s fog is a froxel volume (82 × 50 × 64 at 16:9 with the default size) that compute passes fill:
1. a density pass lights each froxel;
2. a Gaussian blurs the volume along x and y;
3. an integration walks each column along depth.

The scene shader and the sky then read the volume as a 3D texture. Compatibility has no compute shaders. Decision 0545
gave Mobile the same volume with Forward+'s own passes; Compatibility needs passes of its own.

## Change

`rendering/fellow/post/volumetric_fog/compatibility` (off, read at start-up). With it on, an environment with volumetric
fog gets Forward+'s volume, made with fragment passes into an atlas of its slices. The slices sit side by side: 8 × 8
for 64, 656 × 400 texels at 16:9. Two RGBA16F atlases are used in turn.

* **The density pass** (one draw) lights every froxel as Forward+'s density pass does:
  * the environment's density, its scattering (albedo) and emission;
  * the first four directional lights, each with its shadow (the directional shadow atlas, through the scene's own
    `DirectionalShadows` block and its comparison sampler), its fog energy, Henyey–Greenstein's phase and its
    fade-out;
  * the sun's light function (`lights/projectors_in_fog`), at a mip level set by the froxel's width;
  * the ambient light and the sky's radiance, as `Environment.volumetric_fog_ambient_inject` asks.

  Forward+ jitters each froxel by a Halton offset and blends it over frames (temporal reprojection). Here each froxel
  averages two of those offsets.
* **The filter** (two draws) is Forward+'s 7-tap Gaussian along x, then y, within each slice, as
  `rendering/environment/volumetric_fog/use_filter` asks.
* **The integration** (log2 of the depth: six draws for 64) is an inclusive scan.
  * The first pass turns each slice's light and density into its own in-scattering and transmittance over the distance
    from the slice before. This is Forward+'s Beer's law step.
  * Each pass then composes a slice with the one `step` slices nearer: `(a.rgb + a.a × b.rgb, a.a × b.a)`.

  After the last pass every slice holds the integral from the camera, as Forward+'s column walk leaves it.
* **The scene shader** reads the volume where Forward+'s reads its 3D texture: at the fragment's place on the screen
  and its depth over the fog's length, to the power of 1 / the detail spread. It filters linearly within the nearest two
  slices and between them.
  * The base pass blends it over the depth fog as Forward+'s non-legacy blending does: the transmittance, then the
    in-scattered light.
  * The further lights' passes take its transmittance.
  * The volume's parameters are three vectors at the end of FellowEngine's weather block. The atlas sits on the eleventh
    unit from the top (decision 0547).
  * It reaches every material, lit or not, of the colour passes, where the draw leaves a unit of the fragment stage. It
    is decided before FellowEngine's other samplers, which count it: an object without the fog would stand out of it.
* **The sky** reads the last slice at the pixel's place and mixes it in by the fog's sky affect, in a specialization of
  its shader drawn only in a frame with fog. A coloured background gets the fog through stock's fog-only sky pass, now
  drawn when there is volumetric fog.
* **Not in the fog:** omni, spot and area lights (Forward+ reads them from its clusters; `ies_fog` keeps their cones
  out), FogVolumes and GI. Reflection probes and multiview draw no fog, as on Forward+.
* **Needs float colour targets** (on OpenGL ES, `EXT_color_buffer_float`); without them there is no fog, as stock.

**A light function's mip levels.** With only this, `sun_shafts` stayed 3.8 levels from Forward+. Its fog was 5 levels
brighter over the background, and identical (0.59 levels) with the light function left out of both renderers' fog. The
fog reads the light function at far mip levels, so the cause was them:
* the other renderers read the texture's own levels, which `Image.generate_mipmaps()` averages as stored (sRGB-encoded)
  and their sRGB view decodes;
* Compatibility's light function array (decision 0558) made its levels with `glGenerateMipmap`, which averages the
  decoded values. That is brighter: decoding is convex.

The array now copies each level from the texture's own levels where the texture has them at the layer's size, and
decodes them where the other renderers do. This changes `lights/compatibility_light_function`'s picture too, towards
Forward+'s (`sun_function` 0.76 levels from it).

## Measurements

Compatibility on llvmpipe against Forward+'s goldens on lavapipe, levels mean (pixels more than 16 levels off), with
every other Compatibility option on:

| scene | without | **with** |
|---|---:|---:|
| `sun_shafts` | 25.667 (84 933) | **0.364** (1) |
| `materials` | 14.631 (57 241) | **1.709** (1 093) |
| `ies_fog` | 8.688 (17 191) | 7.621 (19 134) |

* **`sun_shafts`.** The shafts through the canopy and the haze over the black background are Forward+'s.
* **`materials`.** What remains is Forward+'s SSR, SSAO, SSIL and glow, which Compatibility does not draw.
* **`ies_fog`.** The haze is there; the spot lights' cones are not, as positional lights are not in the fog yet.
* **Variants of `materials`** (Forward+ against Compatibility, both rendered here):
  * with the ambient light injected (1.0), an emission, an albedo and an anisotropy of 0.6: 2.216 levels. The rest is
    `materials`' own plus the sky's band at the horizon: the sky's radiance is a cubemap here, an octahedral map with
    its own roughness levels there;
  * with depth fog too: 0.912.
* **The froxels' samples.** `sun_shafts` against Forward+: one (the centre) 0.509, two 0.364, four 0.404, eight 0.413,
  sixteen 0.425.
* **With 16 texture units** (`debug/gl_texture_units`): the same pictures.
* **The suite.** 180 scenes (`compatibility_fog`'s 3 new; `compatibility_all`'s `materials` and the two `sun_function`
  pictures of the light function groups re-blessed, the latter 1 level off in a fifth of their pixels from the light
  function's mip levels), the other 174 identical but `gi_cover`, 1 level off in 0.08 % of its pixels (SDFGI's known
  variation); the release template's pictures identical to the editor build's; no errors; 81 minutes in two parts on the
  container's two cores. A first run had the sky's fog as a uniform branch in its shader, which left one pixel of
  `compatibility_all/shadows` (no fog) 1 level off; as a specialization drawn only with fog it is identical.
* **Cost.** Not measured: there is no GPU here. Each frame with fog draws 3 + log2(depth) passes over the atlas, nine at
  the default size:
  * the density pass at two samples a froxel (about 525 000 samples);
  * the filter at 7 reads a texel, twice;
  * the scan at 2 reads a texel, six times.

  Every fragment reads the atlas twice.

## Decision

KEEP, off as the other Compatibility options are: the fog is a per-environment choice, and its cost on a phone or in
a browser is not known.

Rejected:
* **Temporal reprojection** as Forward+'s (a third atlas, last frame's volume reprojected): two fixed samples come
  within 0.4 levels of its picture with nothing to keep between frames.
* **A 3D texture or a texture array, drawn slice by slice:** 64 draws a pass instead of one.
* **The integration as one pass walking each column** (Forward+'s loop): its cost grows with the square of the depth
  (a fragment for every slice walking the slices before it); the scan's with its logarithm.

Next: the omni and spot lights in the fog (`ies_fog`): the frame's lights from the scene's light blocks, the shadowed
ones a pass each with their shadow textures, their projectors from decision 0556's array.

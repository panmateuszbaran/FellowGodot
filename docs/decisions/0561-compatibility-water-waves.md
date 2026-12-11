# 0561 — the water's FFT waves on the Compatibility renderer

Status: **KEEP** (FellowWater3D; no setting) · Branch `fellow/geometry` · Code:
`servers/rendering/fellow_compatibility_water.{h,cpp}` (the node's jobs), `drivers/gles3/effects/fellow_water.{h,cpp}`,
`drivers/gles3/shaders/effects/fellow_water.glsl`, `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`,
`modules/fellow_fluid/fellow_water_3d.{h,cpp}`, `modules/fellow_fluid/fellow_water_shader.h` · Check: the regression
suite's `water` in the `compatibility` and `compatibility_all` groups

## Problem

FellowWater3D's waves are compute kernels on the RenderingDevice (decision 0123): the spectrum evolved, an inverse FFT
in shared memory, the displacement, slopes and foam assembled, the caustics, the mip levels. The Compatibility renderer
has no RenderingDevice, so since milestone 50 the node gave its material no cascade there: the sea was a flat sheet,
and the node's configuration warning said so. Stock-like Compatibility projects (the web, older phones) lost the node's
point.

The shading was off there too. The Compatibility renderer takes a material's `ALBEDO` and `EMISSION` as sRGB (its scene
shader linearizes them) and its screen texture holds the picture as shown, sRGB. The water shader computes in linear
light as on Forward+, so on Compatibility its scattering colour came out dark grey-blue instead of green. Its
reflections were black where a ray met the sky: an sRGB colour times Fresnel, then linearized. With the waves those
reflections became dark speckles on every wave face turned towards the sky.

## Change

The node changes nothing on Forward+ and Mobile. On the Compatibility renderer:
* **The arrays.** The node makes the material's three arrays (displacement, slopes, caustics) as ordinary
  `Texture2DArray`s: RGBA16F, a layer a cascade, with mip levels. They are made again when `wave_resolution` or the
  cascades change.
* **The jobs.** The node sends what it sends the RenderingDevice path, on the render thread, to a table the renderer
  reads (`FellowCompatibilityWater`): the arrays, the spectrum h0 (RGBA32F, sent when it changes) and the frame's
  parameters (the kernels' push constant, 96 bytes, sent when they change: not while the clock stands still).
* **The passes.** At the start of a render, for each node whose parameters changed since its last passes, the renderer
  (`GLES3::FellowWater`) runs the kernels as fragment passes over one cascade's N × N layer at a time:
  * the spectrum evolved: h0 into two RGBA32F arrays at once (the eight fields packed into four complex spectra);
  * the inverse FFT: 2 log2(N) Stockham radix-2 stages, along the rows then the columns, a stage a pass, each texel
    gathering the two inputs it combines, ping-ponging between two pairs of RGBA32F arrays;
  * the displacement, slopes and foam into the node's arrays and an R16F foam array (three targets; the foam's last
    frame read from the other R16F array, as the kernel reads and writes the displacement's fourth channel);
  * the caustics from the slopes, at the two depths;
  * the mip levels by `glGenerateMipmap` (2 × 2 means, as the kernels' downsampling).

  The expressions are the kernels'. The node's material then samples its arrays as on the other renderers.
* **The shading in linear light.** Under `CURRENT_RENDERER == RENDERER_COMPATIBILITY` the water shader decodes what it
  reads from the screen texture (refraction, reflections) with the exact inverse of the power curve the scene shader
  encoded it with. It encodes its `ALBEDO` and `EMISSION` with the inverse of the cubic the scene shader linearizes them
  with (two Newton steps from the power curve), so the renderer gets the linear values back. Decisions 0553 and 0554
  did the same for the terrain's albedo and the interiors' rooms, with the exact sRGB curves (decision 0554's
  `FELLOW_COMPATIBILITY_COLOR_GLSL`). Those miss the renderer's cubic by up to 5 levels in the darks (0.7 on average
  over the range); here the round trip is exact. The first version decoded the screen with the cubic too: 0.01 levels
  from this one.
* **What it needs.** Float colour targets (on OpenGL ES, `EXT_color_buffer_float`). Without them the passes are not
  made and the surface is flat, as before. The configuration warning about Compatibility is gone.

## Measurements

The suite's `water` (open sea, 9 m/s wind, four cascades of 256²). Compatibility on llvmpipe against Forward+'s golden
on lavapipe, levels mean (pixels more than 16 levels off; the largest difference):

| Compatibility | before (flat) | waves, shading as before | **waves, linear light** |
|---|---:|---:|---:|
| stock | 16.722 (75 508; 161) | 14.818 (78 677; 68) | 25.638 (99 323; 81) |
| every Compatibility option on (`compatibility_all`) | 16.722 (75 508; 161) | 14.747 (79 572; 68) | **11.770** (46 070; 56) |
| every option on, linear tone mapping (both renderers) | | | **1.643** (411; 22) |

* **The waves are the kernels'.** With the options on and linear tone mapping, the normals debug view
  (`debug_view` 4) is 0.776 levels from Forward+'s. The normals are 0.08° apart on average, 0.74° at the 99th
  percentile and 1.08° at most. The reflections view (`debug_view` 1: the traced reflections' weight, Fresnel) is 0.796
  levels off; the roughness view 0.803.
* **The colour and the speckles.**
  * The water is now the green it is on Forward+.
  * The speckles are gone. Three or four isolated pixels below the horizon remain darker than their neighbours.
* **What is left with filmic tone mapping is not the water's.** A plain glossy StandardMaterial3D plane under the same
  sky, without the sun, differs from Forward+ by 14.412 levels with the scene's filmic tone mapping. With linear tone
  mapping it differs by 3.434. That renderer's filmic picture of reflected sky is brighter. Its radiance cubemap is
  rendered with the sky shader's default specialization, which tone maps it, and the scene shader tone maps what it
  reads again: the likely cause, not yet tested.
* **Stock Compatibility is brighter.** There, at 25.6, stock's sRGB sum of the sun's pass dominates (decisions 0552 and
  0559). The water now follows that renderer's colour contract as every other material does, and the options bring it
  to 11.8.
* **Rendering in a thread of its own** (`thread_model` 2): the same picture.
* **The whole suite:** 162 scenes (`water` in `compatibility` and `compatibility_all` new), 161 identical, `gi_cover` 1
  level off in 0.08 % of its pixels (its known variation), the release template's pictures identical to the editor
  build's, no errors; every other Compatibility scene unchanged; 67 minutes in two parts on the container's two cores.
* **Cost.** Not measured: there is no GPU here.
  * The passes are 3 + 2 log2(N) a cascade: 19 at N = 256, each over 256² texels, most with two RGBA32F targets.
  * They run once per frame the clock moves, for each water body.
  * Memory per body at 256² and four cascades (1 MiB an RGBA32F layer), about 29 MiB in all:
    * 4 MiB for h0;
    * 16 MiB for the four spectra arrays (the two ping-pong pairs);
    * 1 MiB of R16F foam;
    * 8 MiB for the node's three RGBA16F arrays with their mip levels.
  * The shading adds two cubic evaluations, and for `ALBEDO` and `EMISSION` a power and two Newton steps, per pixel.

## Decision

KEEP, without a setting. The node does nothing unless a scene has it, and on the Compatibility renderer it now draws
what it draws elsewhere.

Limits:
* The reflections take the linear march there, as before: no depth mip levels.
* `get_waves_gpu_time_ms()` stays 0 there. `debug_get_displacement_image()` and `debug_compare_cpu_waves()` stay
  Forward+ and Mobile only: the renderer reads layers back as RGBA8.
* When the Compatibility renderer tone maps in a pass after the scene (glow, SSAO, adjustments, 3D scaling), its screen
  texture holds linear light. The shader cannot tell, and still linearizes it: the reflections and refraction are then
  too dark. By the formulas they are still lighter than before (the curve of the screen's value, times Fresnel, instead
  of the curve of their product). Not rendered.

Rejected:
* **Keeping the shading as it was** with the waves (14.8 levels): every sky reflection a dark speckle on the wave faces,
  the sea grey.

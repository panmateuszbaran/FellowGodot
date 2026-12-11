# FellowEngine — milestone 404 report (the water's waves on Compatibility)

Status: **FINAL** (2026-12-11). Branch `fellow/geometry`. Decision 0561. The cloud container; no GPU.

## What

FellowWater3D's FFT waves are compute kernels, and the Compatibility renderer has no RenderingDevice. Since milestone
50 the sea there was a flat sheet.

Now the node draws its waves there too, without a setting:
* **The arrays.** On Compatibility the node makes its material's three arrays (displacement, slopes, caustics) as
  ordinary RGBA16F texture arrays.
* **The data.** It sends the renderer the spectrum and each frame's parameters, as it sends its kernels.
* **The passes.** The renderer runs the kernels as fragment passes when the parameters change:
  * the spectrum evolved;
  * the inverse FFT's 2 log2(N) Stockham stages, a stage a pass;
  * the displacement, slopes and foam;
  * the caustics;
  * the mip levels.
* **The shading in linear light.** The water's shading now works in linear light there, as on the other renderers.
  * The screen's colours are decoded with the exact inverse of that renderer's encoding.
  * `ALBEDO` and `EMISSION` are encoded with the inverse of the cubic it decodes them with.

  Without this the sea was grey, and with the waves every reflected sky became a dark speckle.

## Checks

* **The suite's `water`.** Compatibility against Forward+, levels mean:
  * with every Compatibility option on: **16.7 (flat) → 11.8**;
  * with linear tone mapping on both renderers: **1.6**.
* **The waves are the kernels'.** The normals debug view is 0.8 levels from Forward+'s: 0.08° apart on average, 1.1° at
  most. The reflections view (their weight and Fresnel) is 0.8 levels off, and so is the roughness view.
* **What filmic tone mapping leaves is not the water's.** A plain glossy plane under the same sky differs by 14.4 levels
  with filmic, 3.4 with linear.
* **Stock Compatibility** (no options) is at 25.6. Stock adds the sun's pass in sRGB, which the options fix (decisions
  0552 and 0559).
* **A separate render thread** gives the same picture.
* **The whole suite:** 162 scenes (`water` in `compatibility` and `compatibility_all` new), 161 identical, `gi_cover` 1
  level off in 0.08 % of its pixels (its known variation), the release template's pictures identical to the editor
  build's, no errors; every other Compatibility scene unchanged; 67 minutes in two parts on the container's two cores.

## Next

* **Compatibility's sky reflections.** A glossy plane reflecting the sky is 14 levels brighter than on Forward+ with
  filmic, 3 with linear. It is the largest difference left in `water`, and likely in other outdoor scenes. The code
  shows a likely cause, not yet tested. Stock renders the radiance cubemap with the sky shader's default specialization,
  which tone maps and encodes it (RGB10_A2). The scene shader only decodes it, and then tone maps the reflections and
  the sky's ambient light a second time.
* **The shared colour snippet.** Decision 0554's `FELLOW_COLOR_OUT` encodes with the exact sRGB curve. That misses the
  renderer's cubic by up to 5 levels in the darks; the water's inverse would make it exact.
* **Defaults (the owner's call).** Whether the seven Compatibility options should be on by default.
* **Cost.** What the waves and the options cost on a phone and in a browser: there is no GPU here.

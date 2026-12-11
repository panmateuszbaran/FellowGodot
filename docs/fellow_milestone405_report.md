# FellowEngine — milestone 405 report (the sky's reflections in linear light on Compatibility)

Status: **FINAL** (2026-12-11). Branch `fellow/geometry`. Decision 0562. The cloud container; no GPU.

## What

Milestone 404 found the largest difference left between Compatibility's and Forward+'s outdoor pictures. Stock's
Compatibility renderer renders the sky's radiance cubemap already tone mapped and encoded to sRGB (the sky shader's
default specialization). The scene then tone maps the reflections and the sky's ambient light a second time. With
filmic, ACES or AgX, every glossy or sky-lit surface outdoors came out too bright.

`rendering/fellow/shading/compatibility_sky_radiance` (off, start-up) keeps that radiance in linear light, as Forward+
and Mobile do:
* the cubemaps are half float;
* the radiance pass leaves the sky linear;
* the filter sums it as it is;
* the scene reads it as it is.

It needs float colour targets. Reflection probes keep stock's path.

## Checks

* **A glossy plane under the sky** (no sun, filmic) against Forward+: **14.4 → 4.3** levels mean.
* **The 50 base scenes**, with every other Compatibility option on:
  * on average **8.4 → 5.9** levels from Forward+;
  * **41** within 8 levels (36 before), **31** within 4 (10);
  * 31 scenes closer, among them `ripples` 13.4 → 3.4, `vehicle` 9.6 → 3.2, `water` 11.8 → 6.9 and `shadows` 6.3 → 2.0;
  * the 17 without a radiance cubemap the same to the pixel;
  * `hair` and `hair_strands` 0.2 levels further.
* **What is left** is mostly what Compatibility does not draw: GI, fog, rainbows.
* **New suite group** `compatibility_sky_radiance` (`materials`, `shadows`, `water`, `ripples`, `vehicle`).
  `compatibility_all` has the option too.
* **The whole suite:** 167 scenes (`compatibility_sky_radiance`'s 5 new, `compatibility_all`'s `materials`, `shadows`
  and `water` re-blessed), 165 identical; `gi_cover` 1 level off in 0.08 % and 0.10 % of its pixels in `base` and
  `sdfgi_gather` (SDFGI's known variation, in the release template's pictures too); every other release picture
  identical to the editor build's; no errors; 71 minutes in two parts on the container's two cores.

## Next

* **Reflection probes on Compatibility** have the same double tone mapping: rendered tone mapped and encoded, then tone
  mapped again where they are read.
* **The water's screen reflections on Compatibility** are tone mapped twice in the same way. The screen texture holds
  the picture as shown.
* **Defaults (the owner's call).** Whether the eight Compatibility options should be on by default. Each brings that
  renderer's picture towards Forward+'s.
* **Cost.** What they cost on a phone and in a browser: there is no GPU here.

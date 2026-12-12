# FellowEngine — milestone 406 report (reflection probes in linear light on Compatibility)

Status: **FINAL** (2026-12-12). Branch `fellow/geometry`. Decision 0563. The cloud container; no GPU.

## What

Milestone 405 put the sky's radiance on the Compatibility renderer in linear light. Its reflection probes had the same
double tone mapping, and one more fault: stock renders a probe's faces as the screen, so each further light is added
after it is encoded.

`rendering/fellow/shading/compatibility_linear_probes` (off, start-up) keeps the probes in linear light, as Forward+ and
Mobile do:
* the probes' cubemaps are half float;
* a probe's pass writes its light as it is: the scene shader's and the sky shader's new `FELLOW_LINEAR_OUTPUT`
  specialization, with the lights added by the blending in linear light;
* milestone 405's filter specialization filters the probes;
* the scene reads them as they are.

It needs float colour targets.

## Checks

* **`lights`** (a chrome ball in a probe, three lights) against Forward+: **4.6 → 2.1** levels mean. The ball was black
  in the probe; it now reflects the floor.
* **`probe_room`** is a new base scene: a probe in an open room under the sky, with filmic tone mapping, the sun and two
  lights. It goes 7.17 → 7.19, not better. The probe's ambient light makes Compatibility's room too dark, on stock's
  path too:
  * without the probe, Compatibility is 2.2 levels from Forward+;
  * the probe changes Forward+ by 0.3 levels and Compatibility by 5.2;
  * with the probe's ambient off, Compatibility is 2.2 again.
* **New suite group** `compatibility_linear_probes` (`lights`, `probe_room`). `compatibility_all` has the option too.
* **The whole suite:** 170 scenes (`probe_room` new in `base`, `compatibility_linear_probes`' 2 new,
  `compatibility_all`'s `lights` re-blessed), 169 identical; `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's
  known variation); the release template's pictures identical to the editor build's; no errors; 61 minutes in two parts
  on the container's two cores.

## Next

* **A probe's ambient light on Compatibility,** too dark. Two leads:
  * Compatibility mixes the probe's light with the environment's sky contribution and ambient energy; Forward+ takes the
    probe's light, times its exposure normalization.
  * The roughest reflections are darker on Compatibility under the sky alone too. A rough metal floor in `probe_room`
    is 23 levels off, darker outside the probe's box as well.
* **Defaults (the owner's call).** Whether the nine Compatibility options should be on by default.

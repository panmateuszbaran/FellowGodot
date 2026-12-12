# FellowEngine — milestone 407 report (rough metals on Compatibility)

Status: **FINAL** (2026-12-12). Branch `fellow/geometry`. Decision 0564. The cloud container; no GPU.

## What

Milestone 406's search for why `probe_room` stays 7 levels from Forward+ found something wider. On the Compatibility
renderer, a white metal ball with roughness 1 under the sky came out at about 60 % of Forward+'s brightness.

The two renderers weigh image-based specular light differently:
* **Compatibility** uses Lazarov's fit with no multiscattering compensation. A rough metal reflected about half its
  light, and smooth surfaces were up to 10 % darker.
* **Forward+ and Mobile** use a DFG table and Filament's compensation `1 + f0 (1 / y - 1)`. They apply the
  compensation to every light's specular term too.

`rendering/fellow/shading/compatibility_multiscatter` (off, start-up) gives Compatibility the same:
* a 16 × 16 table of the same integral, computed offline, in the scene shader;
* the other renderers' formula for the reflections;
* the compensation on every specular term.

## Checks

* **The rough white metal ball:** (92, 101, 121) → **(136, 148, 173)**, against Forward+'s (138, 149, 174).
* **The 51 base scenes** against Forward+, with the other Compatibility options on:
  * on average **5.84 → 5.67** levels;
  * **11** within 2 levels (8 before);
  * 37 scenes closer, among them `ripples` 3.4 → 1.5, `rain` 8.5 → 7.6, `blades` 5.4 → 4.7 and `shadows` 2.0 → 1.4;
  * 13 further, the most `soft_lights` (+0.44) and `materials` (+0.37), besides the GI scenes.
* **What was measured on the way:**
  * Lazarov's sum used for the compensation overcompensates smooth surfaces (mean 5.78). The table replaced it.
  * Compensation on image-based light only, or on the sun only, does not help overall.
  * The first version's global variable broke the shader variants that leave lights out. It was fixed before the suite.
* **New suite group** `compatibility_multiscatter` (`ripples`, `terrain`, `shadows`, `blades`, `rain`).
  `compatibility_all` has the option too.
* **The whole suite:** 175 scenes (`compatibility_multiscatter`'s 5 new, `compatibility_all`'s 7 re-blessed), 174
  identical; `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); the release template's pictures
  identical to the editor build's; no errors, every shader variant compiled; 61 minutes in two parts on the container's
  two cores (the first run of the Forward+ part was cut by a restart of the container and run again).

## Next

* **A probe's ambient light on Compatibility** is still too dark: decision 0563's `probe_room`, without the sun, has
  black walls inside the probe. It is diffuse light, not this milestone's specular light. A probe's roughest level is
  the lead.
* **Defaults (the owner's call).** Whether the ten Compatibility options should be on by default. With all of them, 43
  of 51 base scenes are within 8 levels of Forward+, 33 within 4 and 11 within 2. The rest is mostly what Compatibility
  does not draw.

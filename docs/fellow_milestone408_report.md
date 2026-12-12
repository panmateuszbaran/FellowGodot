# FellowEngine — milestone 408 report (reflection probes' ambient light on Compatibility)

Status: **FINAL** (2026-12-12). Branch `fellow/geometry`. Decision 0565. The cloud container; no GPU.

## What

Inside a reflection probe's box, Compatibility's walls and floor were dark, and black without the sun. Two experiments
showed the probe's content was not the cause:
* a constant probe ambient colour changed nothing;
* reading the probe from a lower mip level changed nothing.

Stock Compatibility without any FellowEngine option does the same.

The cause is in stock's code. An exterior probe mixes its ambient light with the scene's ambient light by its blend,
but the shader calls that before it computes the ambient light, which is still black. So near the box's faces, within
the blend distance, where a room's walls and floor are, the ambient light fades to black.

`rendering/fellow/shading/compatibility_probe_ambient` (off, start-up) blends as Forward+ and Mobile do:
* each probe counts with its share of its blend;
* the environment's ambient light, once computed, fills the rest.

## Checks

* **`probe_room`** against Forward+, with every Compatibility option: **6.95 → 1.92** levels mean. The dark floor and
  wall are gone.
* **`lights`:** the mean is unchanged (1.84 → 1.86), but its pixels more than 16 levels off go from 5 725 to **802**.
* **New suite group** `compatibility_probe_ambient` (`probe_room`, `lights`). `compatibility_all` has the option too.
* **The whole suite:** 177 scenes (`compatibility_probe_ambient`'s 2 new, `compatibility_all`'s `lights` re-blessed),
  176 identical; `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); the release template's
  pictures identical to the editor build's; no errors; 63 minutes in two parts on the container's two cores.

## Next

* **Defaults (the owner's call).** Whether the eleven Compatibility options should be on by default.
* **What Compatibility does not draw** is most of what is left: GI, volumetric fog, rainbows. A simple stand-in for
  volumetric fog (an exponential fog matching its density and colour) is a candidate.

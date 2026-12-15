# FellowEngine — milestone 435 report (every light in view on Mobile)

Status: **FINAL** (2026-12-15). Branch `fellow/geometry`. Decision 0593. The cloud container; no GPU.

## What

The gap analysis after milestone 434 measured the Mobile renderer for the first time since milestone 385. Its mean
distance from Forward+ outside the GI scenes was 2.88 levels, five times Compatibility's. Nearly all of it came from
two scenes:
* `many_lights` (61.9 levels): a street of 160 lights;
* `many_lights_fog` (38.4 levels): the same street in fog.

Mobile lights an object with at most 8 omni and 8 spot lights, chosen by distance to the object's centre, so a long
road gets the lights halfway down it and the rest of the street is dark. Forward+ reads every light from its clusters.
Mobile has the same RenderingDevice and the same cluster builder, but never used them.

**The change (decision 0593):** `rendering/fellow/lights/mobile_clusters`, off by default.
* Each frame Mobile builds Forward+'s light clusters, adding each light as the light buffers are filled.
* The scene shader lights each pixel with every omni and spot light in its cluster, as Forward+ does: masks, baked
  lights, shadows and projectors.

Passes without clusters keep the objects' own lists: reflection probes' faces, several views and vertex lighting.

## Measurements

Mobile with its volumetric fog on, levels from Forward+:

| scene | before | **after** |
|---|---:|---:|
| `many_lights` | 61.9 | **1.07** |
| `many_lights_fog` | 38.4 | **0.92** |

The other 59 base scenes are identical with and without the option. Mobile's mean without the GI scenes went from 2.88
to 1.16; 48 of 61 scenes are within 2 levels (46 before).

**Cost:** not measured, no GPU. The cluster builder's passes run every frame. This is the number to measure on a phone
before turning the option on there.

**The suite:** 297 of 298 scenes (4 new: the `mobile_clusters` group) identical to their goldens and `gi_cover` 1 level
off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the Mobile groups included; the
release template's pictures identical to the editor build's; no errors; 106 minutes.

## Next

Mobile's next gaps (with its fog and clusters), levels from Forward+:
* `screen_light` (5.4);
* `glossy_horizon` (3.4);
* `glow_levels` (3.1);
* `shadowed_street` (2.3), `pos_cache` (2.2), `light_function` (2.2);
* `blades` (2.1), `ripples` (2.1).

Some may have the causes Compatibility's options fixed.

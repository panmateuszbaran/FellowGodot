# FellowEngine — milestone 389 report (positional lights in Mobile's volumetric fog)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0546. The cloud container; no GPU.

## What

Milestone 388 brought the volumetric fog to Mobile without positional lights. Forward+ finds a froxel's lights in its
light clusters, and Mobile builds none, so every froxel read one empty cluster. That cluster now holds the frame's
lights:
* the omni and spot lights whose sphere reaches the fog's stretch of the view (in front of the camera, nearer than the
  fog's length);
* the area lights.

It is written each frame. The fog shader is unchanged: its loops walk the one cluster as they walk any cluster, with
each light's range, shadow and IES profile. Torches, lamps and spotlights now light Mobile's fog.

## Checks

| `ies_fog` on Mobile (two IES spot lights in fog), against Forward+ | levels, mean | pixels more than 16 off |
|---|---:|---:|
| milestone 388 | 7.607 | 19 175 |
| now | **0.807** | **0** |

* `mobile_fog/ies_fog` was blessed again. The other two fog scenes have no positional lights and did not change.
* The whole suite passes: 100 scenes, 99 identical, `base/gi_cover` 1 level off in 0.08 % of its pixels, within its
  known tolerance; 28 minutes.
* The cost is not measured (no GPU). Each froxel walks every light kept: cheap for a few lights, growing with many.

## Next

* On a phone: what the fog costs, with a few lights and with many.
* Dithered hand-overs on Mobile and Compatibility.

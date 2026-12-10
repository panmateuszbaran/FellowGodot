# 0545 — the volumetric fog on Mobile

Status: **KEEP** (an option, off) · Branch `fellow/geometry` · Code:
* `servers/rendering/renderer_rd/forward_mobile/render_forward_mobile.{h,cpp}`: the volume made, filled and bound; the
  background's fog pass;
* `shaders/forward_mobile/scene_forward_mobile{,_inc}.glsl`: the scene shader applies it;
* `servers/rendering/renderer_rd/environment/fog.{h,cpp}`: the update without light clusters or GI;
* `effects/fellow_weather.{h,cpp}`: the fog's parameters in the weather's block;
* `servers/rendering/fellow_settings.{h,cpp}`: `rendering/fellow/post/volumetric_fog/mobile`.

Check: the `sun_shafts`, `materials` and `ies_fog` scenes on Mobile against Forward+'s goldens; the regression suite.

## Problem

Milestone 383's survey of the regression scenes on Mobile left three of the widest gaps to the environment's volumetric
fog:
* `sun_shafts`: 25.2 levels from Forward+;
* `materials`: 13.1;
* `ies_fog`: 9.0.

Stock Godot draws the volumetric fog on Forward+ only (`Environment.volumetric_fog_enabled`'s note). On Mobile, a scene
built round fog — a forest's shafts, a night's haze, the kit's "night" preset — loses it all: the background stays the
clear colour and every object stays sharp. Forward+'s fog is a froxel volume filled by compute passes. They read
Forward+'s light clusters (for positional lights) and its GI, neither of which Mobile has. The scene shader and the sky
then read the volume.

## Change

* **`rendering/fellow/post/volumetric_fog/mobile`** (off; read at start-up): with it on, Mobile makes the fog's shaders
  at its start, as Forward+ does (`is_volumetric_supported()`). Stock Mobile never makes them, so they cost nothing
  without the option.
* **The update.** `Fog::volumetric_fog_update()` now runs without a cluster builder or GI render buffers.
  * The froxels all read one empty cluster: `cluster_shift` 31 and a zeroed buffer of one cluster's five element types.
    The positional-light loops therefore run no iteration, and the area-light loop is specialized out.
  * VoxelGI reads an empty block and white textures.
  * Mobile calls the update after its shadows are drawn and before its render pass. It passes the directional lights
    and their shadows, the shadow atlas, the sky's radiance and the FogVolumes, like Forward+.
  * The volume is made, or dropped, before the sky is set up. Stock's sky then draws the fog over the sky, and over a
    coloured background through the fog-only sky pass (Mobile now draws that pass when there is volumetric fog, as
    Forward+ does).
* **The scene shader** reads the volume at binding 35 of Mobile's render pass set. Its parameters (on, 1 / length,
  detail spread) are a new vec4 at the end of FellowEngine's weather block.
  * It blends the volume with the depth fog as Forward+ does: premultiplied in-scattering and transmittance, in the
    blending that is not legacy.
  * It then turns the result into Mobile's form, a colour mixed in by an amount.
  * Without the option the block's value is 0, and nothing changes.
* Forward+ is unchanged: the fog's update takes its old path whenever it has a cluster builder.

## Measurements

The three scenes on Mobile (lavapipe, full precision) against Forward+'s goldens:

| scene | levels from Forward+, mean (off → on) | pixels more than 16 levels off |
|---|---:|---:|
| `sun_shafts` (a sun's light function in the fog) | 25.195 → **1.116** | 81 737 → **0** |
| `materials` (the fog's haze over the sky and the scene) | 13.149 → **0.863** | 56 933 → **2 277** |
| `ies_fog` (two IES spot lights in fog) | 9.025 → 7.607 | 23 416 → 19 175 |

* In `sun_shafts`, the shafts through the canopy's light function (Forward+'s `lights/projectors_in_fog`) come through.
* In `materials`, what remains is stock Forward+'s SSR, SSAO, SSIL and glow.
* `ies_fog` lacks its lights' cones: they are positional lights, which Mobile's fog does not have yet.

**The suite.**
* A new group, `mobile_fog` (the option on), holds the three scenes; each draws the same picture on a second run.
* Every other picture is unchanged, Forward+'s and Mobile's: 100 scenes, 99 identical, `base/gi_cover` 1 level off in
  0.08 % of its pixels, within its known tolerance; 27 minutes.

**The cost is not measured** (no GPU): the fog's compute passes are Forward+'s, at the project's froxel size (82 × 50 ×
64 at 16:9 with the default size of 64). With nothing in the empty cluster, the light loops cost one cluster read per
froxel.

## Decision

KEEP, off by default, as stock's fog on Forward+ is a per-environment choice.

Next: positional lights in Mobile's fog. Mobile has no clusters; a loop over the frame's omni and spot lights for every
froxel, capped, would light `ies_fog`.

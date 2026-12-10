# 0546 — positional lights in Mobile's volumetric fog

Status: **KEEP** (with `post/volumetric_fog/mobile`, off) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/environment/fog.{h,cpp}` (the cluster written each frame),
`storage_rd/light_storage.h` (`fellow_get_positional_light_count()`) · Check: `mobile_fog/ies_fog` against Forward+'s
golden; the regression suite

## Problem

Decision 0545 (milestone 388) put the volumetric fog on Mobile without positional lights. Forward+'s fog update finds a
froxel's omni, spot and area lights in its light cluster, and Mobile builds no clusters. Every froxel therefore read
one empty cluster. A torch, a street lamp or a spotlight lit nothing in the fog: `ies_fog`, two IES spot lights in
fog, stayed 7.6 levels from Forward+'s.

## Change

The one cluster that every froxel reads now holds the frame's lights, written before the update:
* **The bits.** Each light type's words have a bit for every light in the light buffer
  (`update_light_buffers()`' order, as a cluster's indices are).
* **The filter.** An omni or spot light is left out when its sphere lies wholly behind the camera, or wholly beyond the
  fog's length, in view space. Area lights are all kept.
* **The ranges.** Each of the 32 depth slices covers the first to the last light kept.

The fog shader is unchanged. Its loops walk the one cluster as they walk a cluster on Forward+: per froxel, each light's
range test, attenuation, shadow (the shadow atlas, which Mobile draws) and IES or projector. The area-light loop is
specialized out while there is no area light (decision 0056's constants). Forward+ is unchanged: with a cluster builder
the update takes its old path.

## Measurements

On lavapipe, against Forward+'s golden:

| `ies_fog` on Mobile, the option on | levels, mean | pixels more than 16 levels off | largest difference |
|---|---:|---:|---:|
| decision 0545 (no positional lights) | 7.607 | 19 175 | 91 |
| this change | **0.807** | **0** | 11 |

* The two cones of light in the fog come through.
* What remains is up to one level of banding: Mobile's 10-bit colour buffer.
* `mobile_fog/ies_fog` was blessed again. `sun_shafts` and `materials`, which have no positional lights, are unchanged.
* The whole suite: 100 scenes, 99 identical, `base/gi_cover` 1 level off in 0.08 % of its pixels, within its known
  tolerance; 28 minutes.

**The cost is not measured** (no GPU). Every froxel walks every light kept, where Forward+'s froxels walk their
cluster's. That is fine for a few lights, the usual case on Mobile, and grows with the number of lights in the fog's
stretch of the view.

## Decision

KEEP. A per-tile list built on the GPU, as Forward+'s clusters are, would bound the cost with many lights. That waits
for
a measurement on a phone.

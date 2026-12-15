# 0597 — the Mobile renderer's decals and reflection probes from Forward+'s clusters

Status: **KEEP** (`lights/mobile_clusters`, off, start-up: now decals and reflection probes too) · Branch
`fellow/geometry` · Code:
* `servers/rendering/renderer_rd/forward_mobile/render_forward_mobile.{h,cpp}`: the clusters begun before the
  reflection probe buffer is filled and baked after the decal buffer; each probe and decal added to them
  (`setup_added_reflection_probe()`, `setup_added_decal()`, which Mobile now overrides);
* `servers/rendering/renderer_rd/shaders/forward_mobile/scene_forward_mobile.glsl`: a walk over a cluster's decals or
  probes (`FellowClusterWalk`), used by the decal and reflection probe loops (`FELLOW_MOBILE_CLUSTERS`);
* `servers/rendering/fellow_settings.h`, `doc/tools/fellow_settings_docs.py`: the setting's description.

Check: the regression suite's `mobile_clusters` group (`decals`, `probe_room` and `interiors` added).

## Problem

After milestone 438 the largest gaps between Mobile and Forward+ outside GI and glow were `decals` (0.37 levels) and
`probe_room` (0.31). In `decals` one area differed by up to 161 levels: where a blue and a pink decal overlap, Mobile
drew a different one on top.

Decision 0593 took Mobile's omni and spot lights from Forward+'s clusters. Its decals and reflection probes still came
from each object's own lists. The cull pairs at most 8 of each with an object, in the order it finds them. Forward+
walks a pixel's cluster from the highest index down, and the order decides which of two overlapping decals is drawn
last. An object under more than 8 decals or probes also lost the rest.

## Change

With `rendering/fellow/lights/mobile_clusters` on:
* **The clusters.** They are begun before the reflection probe buffer is filled and baked after the decal buffer.
  Mobile adds each probe and decal to them, as Forward+ does. A probe's or decal's cluster index is its buffer index.
* **The shader.** The decal and reflection probe loops walk the pixel's cluster in Forward+'s order, the highest index
  first, with Forward+'s layer mask test. The walk keeps one 32-bit mask word at a time. Where a pass has no clusters
  (a reflection probe's faces), the loops read the object's lists as before. An object with no decals or probes of its
  own skips them, as stock does.

Off, the shader is stock's after preprocessing and nothing is added.

## Measurements

Every base scene on Mobile (lavapipe, full precision, its volumetric fog, light clusters, float buffers, gaussian mips
and DFG on) against Forward+'s goldens, levels mean (pixels more than 16 levels off):

| scene | before | with this change |
|---|---:|---:|
| `decals` | 0.365 (966) | **0.000** (0) |

* **The other 60 base scenes measure exactly as before.** Mobile's mean without the GI scenes goes from 0.041
  to **0.035**.
* **The Mobile groups' 39 goldens are unchanged.** None of their scenes has overlapping decals or more than 8 decals or
  probes on an object, so their decals and probes come out in the same order.

`probe_room` stays at 0.31: its objects' probes were already Forward+'s. What differs is what the probe shows, the
metal ball's and the box's reflections. The likely cause is the probe's own picture: Mobile renders it into its 10-bit
atlas, which `post/mobile_float_buffers` does not change.

No GPU here, so the cost is counted, not measured:
* the cluster builder draws the decals' and probes' boxes as well as the lights' shapes each frame;
* each pixel of an object under a decal or probe walks its cluster's words instead of a list of up to 8.

The suite: 315 of 316 scenes (3 new in the `mobile_clusters` group: `decals`, `probe_room`, `interiors`) identical to
their goldens and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture
unchanged, the Mobile groups included; the release template's pictures identical to the editor build's; no errors; 100
minutes.

## Decision

KEEP, in the same option: it is the option's purpose, every item in view from the clusters, and it is off by default.
With it, overlapping decals stack on Mobile as on Forward+.

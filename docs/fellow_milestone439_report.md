# FellowEngine — milestone 439 report (Mobile's decals and reflection probes from the clusters)

Status: **FINAL** (2026-12-15). Branch `fellow/geometry`. Decision 0597. The cloud container; no GPU.

## What

After milestone 438, `decals` was one of Mobile's last gaps from Forward+ (0.37 levels). Where a blue and a pink decal
overlap, Mobile drew a different one on top.

Milestone 435 took Mobile's omni and spot lights from Forward+'s clusters. Decals and reflection probes still came from
each object's list of up to 8, in the order the cull found them. Forward+ walks a pixel's cluster from the highest
index down, and that order decides which overlapping decal is drawn last.

**The change (decision 0597):** with `rendering/fellow/lights/mobile_clusters` on, Mobile adds each decal and
reflection probe to its clusters. Its shader walks them in Forward+'s order. Passes without clusters (a probe's faces)
keep the objects' lists.

## Measurements

Mobile with its five options on, levels from Forward+:

| scene | before | **after** |
|---|---:|---:|
| `decals` | 0.37 | **0.00** |

* The other 60 base scenes measure exactly as before. The 39 goldens of the Mobile groups are unchanged.
* Mobile's mean without the GI scenes went from 0.041 to 0.035.
* `probe_room` (0.31) is not about order. What differs is the probe's own picture, which Mobile renders into a 10-bit
  atlas.

**Cost:** not measured, no GPU. The cluster builder draws the decals' and probes' boxes too. A pixel under a decal or
probe walks its cluster's words.

**The suite:** 315 of 316 scenes (3 new in the `mobile_clusters` group: `decals`, `probe_room`, `interiors`) identical
to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture
unchanged, the Mobile groups included; the release template's pictures identical to the editor build's; no errors; 100
minutes.

## Next

What is left on Mobile outside GI:
* `glow_levels` (0.61): the raster glow.
* `materials` (0.33): the glow, and a metal ball's reflection.
* `probe_room` (0.31): the probe's picture.
* `water` (0.19), `impostors` (0.17).

# FellowEngine — milestone 311 report (the local virtual maps' update follows what changes)

Status: **FINAL** (2026-12-03). Branch `fellow/geometry`. Decision 0462. In the cloud only (lavapipe; the GPU not in use).

* **The render thread's side of milestones 308-310**: the scene cull walked every page of every local map every frame
  (5 461 a map), projected every caster into every map and uploaded every table — 0.2-0.25 ms for an omni light's six
  maps with nothing changed, on the cloud's CPU. Measured by section first: the allocation's walk and the casters' scan
  were most of it, the requests' bits and the table the rest.
* **Counts kept as pages change** (decision 0462): pages missing, to draw, resident. A map at rest is not walked, the
  requests' bits are read a word at a time, casters are projected every frame only when dynamic, a table is uploaded only
  when it changed. An omni light at rest 48-52 µs (was 198-249), a spot light 18-22 µs (47-77), the omni light with a
  ball moving through it 90-103 µs (234-379). The same pictures.

## Checks

* Lavapipe: the lab's lattice view at rest, with the ball moving and with a sized light, before and after (the counters,
  three runs each); the picture the same to the level.
* The image regression suite with the release template: 60 of 60 as their goldens (`gi_cover` within its known one
  level), `vsm_local`'s three pictures exact.

## Next

1. Job m306a on the RTX when the GPU may be used: the osteria through the maps (GPU time and frames) — whether the atlas
   can stay undrawn for lights the maps serve.

# FellowEngine — milestone 310 report (sized lights' soft shadows through virtual maps)

Status: **FINAL** (2026-12-03). Branch `fellow/geometry`. Decision 0461. In the cloud only (lavapipe; the GPU not in use).

Milestones 308-309 gave spot and omni lights virtual shadow maps but left lights with a size to the atlas's PCSS — the
osteria's chandelier among them. Now they cast their soft shadows through the maps too.

* **PCSS in the map's tangent space** (decision 0461, under `shadows/virtual/local_lights`, off): a blocker at depth d_b
  hides a receiver at d_r from the light's disk within R (1/d_b − 1/d_r) of it. The blockers are searched on a coarse mip
  (16 taps, each against the receiver's plane so a slanted receiver does not find itself), the penumbra comes from their
  mean depth and is filtered on the mip that fits it (16 bilinear taps). The colour pass asks for the filter's missing
  pages itself — the marking pass cannot know the blockers' depth — so the requests are read back after the transparent
  pass now.
* **Against 64 points spread through the light's ball**: a lattice under a sized spot light 4.04 → 1.51 levels off on
  average, a fence 9.78 → 2.29; decision 0457's scene (boxes, a ramp, a pole) 0.26 → 0.22 with an omni light, 1.10 → 0.89
  with a spot light; an omni light over the lattice, its shadow factor 0.156 → 0.068 off. Stock's PCSS draws thin casters'
  penumbrae far too narrow and dark.
* **A reference that lied**: 64 omni lights' own shadows (paraboloids at 2048 texels) lose much of the lattice's 2 cm bars;
  64 spot lights pointing down from the same ball, through the atlas or through the maps, agree with each other (0.61)
  and with the maps' soft omni light (0.60). The lab's `--ballspot`, `--downspot`, `--noshadow` arms measure that way.

## Checks

* Lavapipe: `benchmarks/tools/spot_vsm/` (thin casters, spot and omni, soft) and decision 0457's scene against the
  references; the filter forced onto the pixel's mip and onto the search's while looking for a darkening that turned out
  to be the omni reference's (as above); the colour pass's requests off (the filter falls back to the coarse mip and the
  picture changes: they matter).
* The image regression suite with the release template: 60 of 60 as their goldens (`gi_cover` within its known one
  level); `vsm_local/soft_lights` new and `vsm_local/spot_shadows` (1 level in 4 pixels, the hard path's refactor)
  blessed after a look.

## Next

1. Job m306a on the RTX when the GPU may be used: now with the osteria through the virtual maps (GPU time and frames).
2. The scene cull's update for the maps (0.3 ms at rest for an omni light on this CPU), and the atlas left undrawn where
   the maps serve the view — the cost side of local virtual shadow maps.

# FellowEngine — milestone 308 report (spot lights' shadows through virtual maps)

Status: **FINAL** (2026-12-03). Branch `fellow/geometry`. Decision 0459. In the cloud only (lavapipe; the GPU not in use).

The first step of milestone 293's (and 269's, 273's) next item: local lights' shadows the virtual way.

* **Why**: a spot light's shadow is one rectangle of the positional atlas — 1024 texels a side by default, whatever the
  cone. Under a 50° light 9 m away that is 2 cm a texel, and Godot's PCF filters over several: a fence's 3 cm slats or a
  lattice's 2 cm bars cast a grey smear, thin poles faint dashes.
* **What** (`rendering/fellow/shadows/virtual/local_lights`, off): each shadowed spot light without a size gets a virtual
  map of its own — its shadow camera's view, 8192 texels a side at mip 0 in pages of 128, six coarser mips — on the sun's
  map's pattern: the depth pre-pass's pixels mark the pages they look up, the scene cull allocates them in a pool of their
  own (64 MB) and draws a page only when it is new or a caster over it changed, the colour passes read the finest resident
  mip at or above the pixel's and fall back to the atlas (still drawn) where a page is missing.
* **Result**, lavapipe against the atlas at 8192: the mean colour difference 15.9 → 1.8 (the fence), 12.4 → 2.3 (the
  lattice), 0.42 → 0.13 (poles 13 m from the light); slats, bars and poles as sharp as at 8192. 12-75 pages a view; none
  drawn at rest; a ball moving through the light draws 2 pages a frame, no trail; two lights two maps.
* **Not yet**: omni lights (six maps a light), sized lights' soft shadows through the pages (they keep the atlas's PCSS),
  the atlas left undrawn where the maps cover the view (the cost side), a moving light (its map starts over each frame:
  the atlas). The GPU time is not measured.

## Checks

* Lavapipe, `benchmarks/tools/spot_vsm/`: four views (wide, the fence's shadow, the lattice's, far poles) in three arms
  (stock, the virtual map, the atlas at 8192); a moving ball and a second spot light against the reference; the counters
  at rest (no page drawn after the casters settle).
* The image regression suite with the release template: 59 of 59 as their goldens (`gi_cover` within its known one
  level), the three new pictures (`base/spot_shadows`, `vsm_local/spot_shadows`, `vsm_local/pos_cache`) blessed after a
  look; with the option off every other picture as before.
* The class reference: `ProjectSettings.xml` regenerated (428 settings described), valid against `class.xsd`.

## Next

1. Omni lights through six maps each (the osteria's chandelier, the square's lamps), then sized lights' soft shadows
   through the pages.
2. Job m306a on the RTX when the GPU may be used (decisions 0453-0458), and this option's GPU time.

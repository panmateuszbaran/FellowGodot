# FellowEngine — milestone 259 report (the virtual shadow map's soft shadows)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0400.

The virtual shadow map (milestones 255-258) made the sun's shadows as sharp as its texel at every distance — a roof's
shadow fifteen metres down a facade as crisp as a foot's on the paving — where the cascades it replaced were soft from
the sun's angular size (the showcase's sun: 2.5°, a blur of 1.2). The map now has a PCSS of its own.

* **The search** (`shadows/virtual/soft`, `soft_search_distance` 20 m): within 20 m × tan(angular size) × blur of the
  receiver (1.05 m in the showcase), on the level whose texel is a sixteenth of that (12.8 cm; its pages marked with the
  pixel's own), the kernel's taps compared with the receiver's plane. Shared by pixel quads where the GPU has quad
  operations (each pixel a quarter of the taps).
* **The penumbra** a parallel light's: the blockers' mean height over the receiver × tan(angular size) × blur — sharp
  where a caster touches the ground, wider as it rises. The cascades' PCSS blurs every shadow alike.
* **The filter** on the level whose texel is an eighth of the penumbra, or the finest under it whose page at the pixel
  holds the dynamic casters; its taps through the page found at the pixel where they fall in it. The sharp filter where
  no blocker is found (thin casters the sparse search misses keep their shadows).
* lavapipe: the lab's mast sharp at its foot and fading upwards, the board's penumbra about 30 cm, the cascades' rings
  of noise gone; the rooftops' facades soft, no acne. The regression suite 48/48 exact (the map off).
* RTX, the square by day: the opaque pass 2.43-2.47 → 3.28-3.38 ms, GPU 9.04-9.17 → 10.19-10.43 ms (the cascades' soft
  shadows: 9.95 ms). The search accounts for about half (+0.41-0.45 ms with its result dropped), the filter's taps for
  the rest (half of them −0.25 ms); sharing the search by quads saves 0.13 ms. Tried and dropped, the same cost: one
  tap rotation per 4 × 4 pixels, one filter path for a warp's pixels; the taps fetched four at a time through the page
  at the pixel are kept (no dearer). The cascades' PCSS costs the opaque pass about as much.
* Pictures with every frame drawn (`docs/showcase/vsm_soft_m259.jpg`): the palazzo's shadow down its facade soft, the
  people's sharp at their feet; the soft map 4.05 levels from the cascades' look, the sharp map 5.15.
* On the way: the lab's pictures had differed from run to run because the showcase's clouds' shadows drift with the
  wall clock (`vsm_look.gd` turns the clouds off); and image runs without `climb_look.gd --draw_all=1` draw only the
  frames they save, so the map's pages never arrive there — the cascades had shaded every RTX picture of milestones
  258 and 259 until then (decision 0399 has a note).

`shadows/virtual/soft` off gives milestone 258's sharp map back (−0.85 ms on the square).

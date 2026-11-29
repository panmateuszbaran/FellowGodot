# 0400 — The virtual shadow map's sun shadows soft from its angular size

Status: **KEEP**, on wherever the virtual shadow map is on (`shadows/virtual/enabled`, off by default) and the light
has an angular size and a shadow blur · Branch `fellow/geometry` · Settings: `rendering/fellow/shadows/virtual/soft`
(on), `rendering/fellow/shadows/virtual/soft_search_distance` (20 m), `rendering/fellow/debug/vsm_soft_variant`
(diagnostics) · Code: `scene_forward_clustered.glsl` (`fellow_vsm_texel()`, `fellow_vsm_soft()`,
`fellow_vsm_shadow()`'s new arguments), `effects/fellow_virtual_shadow.glsl` (the mark pass: the search level's pages),
`render_forward_clustered.cpp` (the header's search radius; the specialization bit `fellow_vsm_quad`),
`fellow_virtual_shadow.h`, `fellow_settings.cpp` · Check: `showcase/tools/vsm_look.gd` (`--sun_size`, `--blur`,
`--taa=1`, the view `soft`), `climb_look.gd` on the RTX

## Problem

The virtual shadow map (decision 0396) filtered every texel's comparison over two texels of the pixel's own level: its
shadows were as sharp as the level's texel at every distance. The cascades it stands in for (decision 0399) are soft
where the light has an angular size and a shadow blur: their PCSS widens the penumbra with the distance from the caster
(the showcase's sun: 2.5° with a blur of 1.2). With the map on, the showcase's shadows turned razor-sharp — a roof's
shadow fifteen metres down a facade as crisp as a foot's on the paving.

## Change

* **A blocker search** (`soft`, with a light that has an angular size and a blur, as the cascades' soft shadows take
  them): within `soft_search_distance` × tan(angular size) × blur of the receiver across the light (the showcase: 20 m ×
  tan 2.5° × 1.2 = 1.05 m), on the level whose texel is a sixteenth of that radius (12.8 cm), the penumbra kernel's taps
  (the quality's count, rotated per pixel and frame as the cascades'): a tap is a blocker where its texel's caster is
  above the receiver's plane there (the plane through the receiver along its geometric normal, as the sharp filter's)
  by more than that texel. The mark pass asks for that level's pages around each pixel, with its own.
* **A parallel light's penumbra**: the blockers' mean height over the receiver times tan(angular size) × blur (decision
  0005's form; stock's cascades divide by the blocker's distance from their near plane instead, a little wider), at most
  the search radius. Sharp where the caster touches the receiver, wider as it rises: contact-hardening.
* **The filter** on the level whose texel is an eighth of the penumbra (at least the pixel's own, at most the search
  level: few cache misses), or the finest under it whose page at the pixel holds the dynamic casters; the kernel's taps
  compared each with the receiver's plane at its texel's centre less that texel, four fetched at a time through the
  page at the pixel. A tap whose page is missing takes the next coarser resident level's.
* No blocker found, or a penumbra under a texel and a half of the pixel's level: the sharp filter as before (thin casters
  the search's sparse taps miss keep their shadows).
* **The search shared by pixel quads** where the GPU has quad operations in fragment shaders and the quad's four pixels
  all look up the map with receivers within 10 cm of one another along the light: each takes a quarter of the taps and
  the quad sums them (decision 0042's way for the cascades).

## Checks (lavapipe)

* `vsm_look.gd --sun_size=2.5 --taa=1` (a 5 m mast, a board 2 m up on a leg, the row of casters): the board's shadow
  with a penumbra about 30 cm wide, the mast's shadow sharp at its foot and fading towards its top's, the leg's sharp
  at the ground — where the cascades' PCSS blurs everything alike (the mast's shadow gone, the balls' shadows rings of
  noise). The ground away from the shadows the same as the sharp map's.
* The rooftops' square (`weathering_look.gd --lite=1`): the facades' shadows soft, no acne; the view east 1.26 levels
  on average from the sharp map's, the close view of a facade (sills, shutters, cornices) 5.4.
* On the way: the lab's pictures had differed from run to run — the showcase's clouds' shadows drift with the wall
  clock; `vsm_look.gd` turns the clouds off (`--clouds=1` keeps them).
* The regression suite (the map off): 48 of 48 exact.

## Checks (RTX 5070 Ti Laptop, 1920 × 1080, the showcase)

* The first version (each pixel's own 12-tap search, the filter on the pixel's level or the search's): the square by
  day, soft against sharp (14 s, two runs each): the opaque pass 2.39-2.43 → 3.38-3.40 ms, the shadow passes
  1.40-1.43 → 1.74-1.76 ms (the search level's pages under the people drawn again each frame: 1 810 → 2 370 draws),
  GPU 8.67-9.06 → 10.04-10.26 ms — the cascades' soft shadows (the map off, decision 0399) 9.95 ms. The demo 7.20 →
  8.43 ms.
* The search shared by quads, the filter's level from the penumbra: the opaque pass 3.28-3.37 ms (sharp 2.43-2.46),
  GPU 10.13-10.16 ms (sharp 9.03-9.07); the demo 7.65 ms (sharp 6.58).
* Where the cost is (`debug/vsm_soft_variant`'s probes, the square by day, the laptop warmer by then: sharp 2.61-2.73
  ms): the search alone (its result dropped for the sharp filter's) +0.41-0.45 ms, half the filter's taps −0.25 ms, the
  search not shared by quads +0.13 ms. Tried and dropped (the same cost within the runs' spread): one tap rotation for
  each 4 × 4 pixels (neighbours' taps on the same texels), one filter path for a warp's pixels (no sharp fallback),
  the taps read through the page found at the pixel, the taps fetched four at a time (kept: no dearer, fewer table
  reads). The cascades' PCSS cost the opaque pass about as much (decision 0399: 3.14 against the sharp map's 2.41 ms).
* Pictures, every frame drawn (`climb_look.gd --draw_all=1`, frame 600): the square by day 2.49 levels on average from
  the sharp map's, the cascades (the map off) 4.05 from the soft map's and 5.15 from the sharp map's — the soft map
  closer to the look the showcase had; the facades' shadows soft at a distance, the people's sharp at their feet. The
  osteria's door 0.30 from the sharp map's.
* On the way: image runs without `--draw_all=1` draw only the frames they save, so the map's pages (marked by the
  frames drawn, read back a few frames late) never arrive and the cascades shade those pictures — and SDFGI's light and
  the smoke's light volumes go stale (the square at night white, black smoke on the facades). The first pictures of
  this milestone, and decision 0399's, compared the cascades with the cascades.

## Decision

KEEP on with the map: the look the cascades gave, with contact-hardening they did not have.

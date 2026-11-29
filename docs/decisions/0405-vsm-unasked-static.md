# 0405 — The finest levels' pages no pixel asks for any more hold the static casters alone

Status: **KEEP**, on wherever the virtual shadow map is on · Branch `fellow/geometry` · Setting: `rendering/fellow/shadows/virtual/unasked_static` · Code:
`servers/rendering/renderer_scene_cull.cpp` (`_fellow_vsm_update`: a page's static-only test), `fellow_virtual_shadow.h`
· Statistics (`RenderingServer.fellow_get_stats()`): `shadows_virtual_movers`, `_drawn_new`, `_drawn_static`,
`_drawn_dyn_fine` (levels 0-2), `_drawn_dyn_mid` (3-5), `_drawn_dyn_coarse` (6 and over), `_static_draws`,
`_dynamic_draws`; `climb_look.gd` prints their means over the measured frames · Check: `climb_look.gd` on the RTX (the
hay cart's orbit, the demo, the square), `vsm_look.gd` on lavapipe

## Problem

The virtual shadow map cost the hay cart's orbit at 90°/s more than the cascades alone (decision 0401: GPU 11.90-12.63
against 10.45-11.39 ms, the shadow passes 2.56-2.78 against 1.81-1.98 ms). Decision 0404's distant movers made no
difference; the map's drawn pages taken apart (RTX, means over the measured frames):

| view | pages drawn | new | static layers | made again for movers: levels 0-2 / 3-5 / 6+ | dynamic draws | shadow passes |
|---|---|---|---|---|---|---|
| the square by day (still) | 143.9 | 0.0 | 2.1 | 49.2 / 83.8 / 8.8 | 825 | 1.82 ms |
| the hay cart, still | 167.0 | 0.0 | 1.9 | 91.0 / 67.4 / 6.8 | 804 | 2.22 ms |
| the hay cart, orbiting | 404.2 | 1.7 | 4.4 | 314.1 / 78.3 / 7.4 | 920 | 2.75 ms |
| the demo | 498.7 | 1.0 | 3.2 | 437.3 / 49.9 / 8.2 | 397 | 1.27 ms |

Nearly every page drawn is one made again for the dynamic casters over it (the people, animated), and a moving camera
multiplies those of the finest levels (2 to 8 mm texels): a page stays resident after its pixels have gone, until the
pool needs it, and is made again every frame a person's box covers it. A pixel looks up its own level and coarser ones,
never finer: a page of a level no pixel asks for any more is looked up only by a pixel whose own page is missing.

## Change

The near band's rule (decision 0401) for every level under it: a page of the finest levels that no pixel asks for (in
the requests last read back) holds the static casters alone — made again from its static layer once, when it held
dynamic ones, and not again for them; the page table marks it static-only (bit 28), so the soft shadows do not take it
below their search level. When a pixel asks for it again it is made again with the dynamic casters, as a new page is
drawn: a frame or three after the pixel first looks (the requests' delay), as before for a page not resident.

## Checks (lavapipe)

* `vsm_look.gd`, the views near, top, near again and the row, 24 frames each, the ball swinging (`--move=1`), sharp
  and soft (2.5°): every picture the same pixels with and without; looking down after the near view, 116 → 51 pages
  drawn a frame (made again for the ball on levels 0-2: 70 → 5).
* The regression suite (the map off): 48 of 48 exact.

## Checks (RTX 5070 Ti Laptop, 1920 × 1080, the showcase; two runs each, alternating)

| view | pages drawn | made again, levels 0-2 | dynamic draws | shadow passes | GPU |
|---|---|---|---|---|---|
| the orbit, off | 404.2 | 314.1 | 920 | 2.65-2.77 ms | 12.26-12.64 ms |
| the orbit, on | 168.5 | 78.4 | 820 | 2.38-2.44 ms | 12.27-12.48 ms |
| the orbit, the cascades alone | — | — | — | 1.86-2.09 ms | 10.57-11.65 ms |
| the demo, off | 498.7 | 437.3 | 397 | 1.17-1.26 ms | 7.90-8.53 ms |
| the demo, on | 143.7 | 82.3 | 309 | 1.05-1.07 ms | 8.30-8.31 ms |
| the square, off | 143.9 | 49.2 | 825 | 1.66-1.83 ms | 9.69-10.38 ms |
| the square, on | 113.2 | 18.5 | 807 | 1.78-1.79 ms | 10.29-10.34 ms |

The GPU's frame drifts by half a millisecond between runs of one configuration (the laptop's clocks); the shadow passes
hold: −0.2 to −0.4 ms in the orbit, −0.1 to −0.2 ms in the demo, the square within its spread. Pictures of the orbit,
every frame drawn: on against off at the floor of two runs with it on (0.27-0.50 levels on average) but where the
fountain's spray and the chimneys' smoke differ (they differ between any two runs); of the cart, still, 0.42-0.46.

## Decision

KEEP on. The cascades alone are still cheaper on the fast orbit (the shadow passes 1.86-2.09 ms; the opaque pass 0.6 ms
less with their soft shadows than with the map's): what the orbit draws now is the pages its pixels ask for.

## Later

Milestone 270 (decision 0412): the lavapipe check above looked at views settled for 24 frames. In the first frame of a
view turned back to, a dynamic caster's shadow on a page no pixel had asked for was missing (sharp and soft) and the
soft shadows took every static penumbra from a coarser level, until the pixels' requests came back (the third frame:
the same pixels). Decision 0412 asks for the pages of the dynamic casters the camera has just begun to see (every one
after a cut) in the frame, and marks a static page static-only only while a dynamic caster is over it.

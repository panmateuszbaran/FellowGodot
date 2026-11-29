# 0412 — A view turned back to: its dynamic casters' pages asked for in the frame, the static pages whole

Status: **KEEP**, both on wherever the virtual shadow map is on · Branch `fellow/geometry` · Settings:
`rendering/fellow/shadows/virtual/predict_dynamic`, `rendering/fellow/shadows/virtual/complete_static_pages` · Code:
`servers/rendering/renderer_scene_cull.cpp` (`_fellow_vsm_update`: the prediction after the near band's requests; the
table's static-only bit), `renderer_scene_cull.h` (`FellowVSMCandidate`'s box, `FellowVSMState`'s casters seen and the
last cut), `fellow_virtual_shadow.h` · Statistics: `shadows_virtual_predicted_casters`, `_predicted_pages` · Check:
`vsm_look.gd` on lavapipe (`--views=near,top,near --settle_first=100 --settle_last=1`: the first frame of a view turned
back to), `climb_look.gd` on the RTX

## Problem

Decision 0405 left a page no pixel asks for any more with the static casters alone, and its check looked at views
settled for 24 frames. The first frames of a view turned back to (lavapipe, the lab's near view after the view from
above, against the same view with 0405 off — the pages kept whole):

* the casters settled (static from their 60th frame on), the ball and the box over the glass swinging: sharp, the
  swinging box's shadow on the glass and the ground under it missing in the first frame (6 900 pixels differing by
  more than 8 of 255); soft, the same and every static penumbra from a coarser level (36 000 pixels; 0.96 levels on
  average): the soft shadows look past a static-only page to a coarser one;
* the casters new (under 60 frames old: all dynamic, as in a level's first second): the near view with no shadows at
  all in its first frame;
* from the third frame on, the same pixels as with the pages kept whole.

A pixel's request reaches the map a frame or more after it was made (read back); until then a page it now asks for
holds what it held. As decision 0405 said, a page not resident fared the same; a view turned back to, a cut, people
walking into the view all show it.

## Change

* **The dynamic casters' pages predicted** (`predict_dynamic`): the dynamic casters in the camera's cull of this frame
  (last frame's casters, their boxes then) that the camera has seen for fewer than 4 frames, and every one it sees in
  the 4 frames after a cut (the camera over a metre or 10° in a frame), ask for the pages under them (their light-space
  boxes, a pixel's 4.5 texels around) on the levels the pixels around them ask for: their boxes' depths along the view
  through the pixels' level formula, and the soft shadows' search level as far as its radius reaches. A level where
  the box covers more than 4 × 4 pages is left to the pixels, and at most 128 pages a frame are asked for that no
  pixel had.
* **The static pages whole** (`complete_static_pages`): the table marks a page static-only (the soft shadows then look
  past it) only while a dynamic caster's box is over it, now or the frame before; without one a page holding the static
  casters alone is whole.

## Tried and changed

The prediction for every dynamic caster in view, their bounding spheres' depths (the first version): on the RTX
740-790 pages drawn a frame instead of 110-170 (9 500-10 600 pages asked for that no pixel had: the people's parts,
large casters' finest levels over their whole boxes), the wall clock's frame +1 to +3 ms. The pixels' requests ask for
fewer: a caster the camera has seen for a few frames is theirs.

## Checks (lavapipe)

`vsm_look.gd`, the lab's views near, top and near again, the casters settled (100 frames first), the ball and the box
over the glass swinging, the last view's first frame against the same frame with decision 0405 off (the pages kept
whole: the reference) — pixels differing by more than 8 of 255, the mean difference in levels:

| | sharp | soft (2.5°) |
|---|---|---|
| 0405 alone (milestone 269's binary) | 6 928 px, 0.29 | 36 250 px, 0.96 |
| the prediction alone | 1 px, 0.00 | 35 282 px, 0.93 |
| both | 1 px, 0.00 | 9 095 px, 0.28 |
| both, the third frame | 1 px, 0.00 | 9 022 px, 0.27 |
| 0405 alone, the third frame | 0 | 0 |

The soft shadows' remaining difference is not the transient's (the third frame has it too): with whole static pages
the soft filter takes the level decision 0400 meant for it (a texel an eighth of the penumbra) where the near band's
page there is whole, instead of the pixel's own finer one; the grain of the penumbrae differs, not their shape
(pictures). The settled views (row, near, far, top; 24 frames each), both on against both off: sharp, the same pixels
but 33 in the row (a page resident on another level since the first frames); the near view's first frame after the cut
predicted one caster's 4 pages. With the casters new (the views 24 frames each: all 131 dynamic at the return), the
first frame back: sharp 105 737 → 36 009 pixels differing (8.6 → 3.1 levels on average; 121 casters predicted, 80
pages: the rest large casters left to the pixels and casters out of view whose shadows are in it), soft 39 185 →
9 760. The regression suite (the map off): 48 of 48 exact.

## Checks (RTX 5070 Ti Laptop, 1920 × 1080, the showcase)

Both off (decision 0405 alone), the prediction alone and both on, two rounds alternating; means over the measured
frames (the laptop's GPU drifts by 0.3-0.5 ms between rounds, more than any difference within one):

| view | pages drawn a frame | pages predicted no pixel had | the map's CPU update | shadow passes | opaque pass | wall clock |
|---|---|---|---|---|---|---|
| the square by day, off | 112.3 | — | 0.49-0.58 ms | 1.55-1.67 ms | 3.19-3.47 ms | 12.10-12.47 ms |
| on | 113.1 | 0.4 | 0.56-0.65 ms | 1.53-1.73 ms | 3.10-3.54 ms | 11.84-12.68 ms |
| the demo, off | 142.8 | — | 0.61-0.68 ms | 0.86-0.95 ms | 2.39-2.70 ms | 10.65-10.96 ms |
| on | 143.1 | 0.2 | 0.63-0.70 ms | 0.87-0.98 ms | 2.42-2.74 ms | 10.56-11.01 ms |
| the hay cart's orbit, 90°/s, off | 167.3 | — | 0.57-0.69 ms | 2.03-2.30 ms | 3.44-3.93 ms | 13.55-14.59 ms |
| on | 170.4 | 2.8 | 0.68-0.80 ms | 2.06-2.21 ms | 3.45-3.68 ms | 13.66-14.04 ms |

The square turned away for a second and back (`climb_look.gd --look_away=60`; `docs/showcase/vsm_return_m270.jpg`),
the first frame back against the same frame never turned away: with decision 0405 alone the woman in the long dress
casts no shadow and the banners on PalazzoOcra none on its front (their pages on the near band's levels hold the static
casters alone, and the soft shadows look past them); with this decision both are there, as never turned
away (the rest of the difference the exposure, adapted to the other way for a second, and the gas). The pages kept
whole (decision 0405 off) fare as 0405 alone there: those pages are the near band's, static-only since milestone 260.

The prediction alone draws the same pages as both; neither changes the GPU's passes measurably. The CPU's update of the
map takes 0.03-0.12 ms more (the dynamic casters in view looked up every frame: 430 of them in the showcase). Pictures
(6 frames of the square and of the orbit, every frame drawn): both on against both off 0.35-0.37 and 0.24-0.42 levels
on average, both off twice 0.34-0.36 and 0.28-0.58 — the floor (the fountain's spray, the gas).

## Decision

KEEP both on. A view turned back to, cut to or walked into has its dynamic casters' shadows and its static penumbrae
from its first frame, as a page kept whole would give them, for 0.8-3 more pages drawn a frame and 0.03-0.12 ms of the
CPU. Decision 0405's pages no pixel asks for keep the static casters alone; its savings stay
(170 pages a frame in the orbit, not 404).

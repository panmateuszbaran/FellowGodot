# FellowEngine — milestone 270 report (a view turned back to: its shadows from its first frame)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0412.

* **The first frames of a view turned back to** (`vsm_look.gd --views=near,top,near --settle_last=1`, new): decision
  0405 (milestone 263) left the pages no pixel asks for with the static casters alone, checked on views settled for 24
  frames. In the first frame back, before the pixels' requests return, the lab's swinging box had no shadow on the
  glass or the ground (sharp and soft), and the soft shadows took every static penumbra from a coarser level (36 000
  pixels differing from the pages kept whole); with casters under 60 frames old (all dynamic, a level's first second)
  the near view had no shadows at all. From the third frame on, the same pixels.
* **The dynamic casters' pages asked for in the frame** (`shadows/virtual/predict_dynamic`): the dynamic casters the
  camera has seen for fewer than 4 frames, and every one in the 4 frames after a cut (over a metre or 10° in a frame),
  ask for the pages under them on the levels the pixels around them ask for (their boxes' depths, the soft search
  level). At most 4 × 4 pages a level a caster, 128 pages a frame no pixel had.
* **Static pages whole** (`shadows/virtual/complete_static_pages`): a page holding the static casters alone is marked
  static-only for the soft shadows only while a dynamic caster is over it.
* lavapipe, the first frame back against the pages kept whole: sharp 6 928 → 1 pixel differing, soft 36 250 → 9 095
  (what is left the penumbrae's grain: the soft filter now on the level decision 0400 meant for it where the band's
  page is whole, in every frame, not a transient). Settled views: the same pixels but 33 (sharp).
* RTX, two rounds: 0.2-2.8 pages a frame predicted that no pixel had, 0.8-3 more drawn (113, 143, 170 a frame on the
  square, the demo, the orbit), the map's CPU update +0.03-0.12 ms, the shadow and opaque passes and the wall clock
  within their spread; pictures at the floor of two runs.
* The first version predicted every dynamic caster in view from its bounding sphere: 740-790 pages drawn a frame
  instead of 110-170, the wall clock +1 to +3 ms — the pixels' requests ask for fewer, and a caster seen for a few
  frames is left to them.
* The night's long-play check (the weather 300 s, the demo 300 s, the night 180 s on milestone 269's binary): no errors
  but one at exit after the night (`PagedAllocator` pages of `VariantPools::BucketMedium` in use), there since at least
  milestone 242.
* **The showcase** (`climb_look.gd --look_away=60`, new: a still view turned the other way for a second before the
  saved frames; `docs/showcase/vsm_return_m270.jpg`): the square's first frame back with decision 0405 alone had no
  shadow under the woman in the long dress nor beside PalazzoOcra's banners (their pages on the near band's levels,
  static-only since milestone 260 — the same with 0405 off); with decision 0412 they are there, as in the frame never
  turned away.
* The regression suite 48/48 exact.

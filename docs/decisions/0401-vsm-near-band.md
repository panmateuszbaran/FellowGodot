# 0401 — The virtual shadow map's near band: no cascades while the camera turns

Status: **KEEP**, on wherever the cascades are replaced (`shadows/virtual/replace_cascades`, decision 0399) · Branch
`fellow/geometry` · Settings: `rendering/fellow/shadows/virtual/near_band_ratio` (8),
`rendering/fellow/shadows/virtual/near_band_levels` (5) · Code: `servers/rendering/renderer_scene_cull.cpp`
(`_fellow_vsm_update`: the band's requests, its completeness, its pages' static casters;
`_fellow_vsm_can_replace_cascades`), `renderer_scene_cull.h`, `fellow_virtual_shadow.h` (`VSM_ENTRY_STATIC_ONLY`),
`scene_forward_clustered.glsl` (`fellow_vsm_texel()`'s `p_static_from`) · Check: `showcase/tools/vsm_look.gd`
(`--settle_first`, the view `back`), `climb_look.gd --program=hay --hay_turn=90` on the RTX

## Problem

Decision 0399's open point. The pages a view looks up are marked by its depth pre-pass and read back a few frames late;
after a turn the new pixels' pages are missing for those frames, and a coarse level's half-metre texels lose small
casters' shadows. So the cascades stood in whenever the camera had turned more than 2° or moved more than half a metre
over the last four frames — whenever a player turns the camera: the cascades' culling and passes came back, and the
map's saving was only the still camera's.

Unreal ends this by marking the pages on the GPU in the frame that shades them and drawing them there, its geometry
culled on the GPU too. Here the casters' passes are built on the CPU from the pages to draw, before the frame's depth is
known; marking on the GPU in the frame would need the pages' allocation and the passes' culling on the GPU as well.

## Change

* **The near band** (`near_band_levels` levels under the coarse ones: with 2 mm texels and 0.5 m coarse ones the levels
  of 1.6 to 25.6 cm) keeps resident, whatever the pixels ask for, a square across the light around the camera, as far as
  a pixel there may take its shadow from that level while its own pages are missing — its texel at most `near_band_ratio`
  times the pixel's: level l reaches 2 × its texel / (the ratio × a pixel's size per metre of depth). At 1080p with a
  60° view: 3.7 m for the 1.6 cm level, 60 m for the 25.6 cm one; 151 pages over the square. A turn finds its new
  pixels' pages there (or finer, its own, a few frames later); a cut within the band too.
* **Static casters alone** on the band's pages no pixel asks for (as on the coarse levels): a page under a person is
  made again every frame, and the band lies under every person near the camera. A page a pixel asks for holds the
  dynamic casters as before; one no longer asked for is made again from its static layer once. The page table marks the
  static-only pages (bit 28): the soft shadows' search and filter (decision 0400) do not take them below the search
  level (a person's shadow would be missing there; the first version did, and the lab's soft shadows went patchy where a
  filter tap fell on the band), the sharp filter's fallback does.
* **The cascades not drawn while the camera turns**: with the band and the coarse levels complete the last frame, the
  map 8 frames old and the light unturned, only a cut farther than half the band's finest reach since the last frame
  (1.9 m at 1080p) waits a frame for its band. Without the band (`near_band_ratio` 0) decision 0399's stillness rule.

## Checks (lavapipe)

* `vsm_look.gd`, the row settled 80 frames (the scattered boxes static by then: a caster is dynamic for its first 60
  frames, and dynamic casters are not on the band's static pages), then turned round (`back`, 3 000 boxes the row did
  not see), the map sharp: 1 frame after the turn the band against the settled picture 0.123 levels on average (1 733
  pixels over 24 levels), the cascades standing in (decision 0399) 0.125 (1 793); 3 and 6 frames after both 0.001. The
  band's frame after the turn drew no cascades.
* The regression suite (the map off): 48 of 48 exact.

## Checks (RTX 5070 Ti Laptop, 1920 × 1080, the showcase)

* The camera orbiting the hay cart at 90°/s, 8 m out (14 s, two runs each): the band 952 frames of 960 without the
  cascades, GPU 11.90-12.63 ms, the shadow passes 2.56-2.78 ms, the render thread 4.93-5.10 ms; without it (decision
  0399's rule: the cascades drawn every frame beside the map) GPU 12.82-14.08 ms, 3.79-4.18 ms, 5.72 ms; the map off
  (the cascades alone) GPU 10.45-11.39 ms, 1.81-1.98 ms — a fast orbit makes many new pages a frame.
* The square by day (a still camera): the band costs nothing (GPU 10.13-10.16 against 10.19-10.24 ms without it).
* The demo: 151 band pages fill the 1 024-page pool (resident 1 024).
* Pictures of the orbit, every frame drawn: the band (352 of 360 frames without the cascades) against the cascades
  standing in (none skipped) 0.71-0.84 levels on average, 190-3 435 pixels over 24 levels — the cart's and the people's
  shadows the same.

## Decision

KEEP on.

## Rejected

* **Fewer new pages a frame while the camera moves** (`max_new_pages_per_frame` 512 → 128, 48, the band their
  fallback): the orbit's frame the same (GPU 11.40-11.55 ms all three) — its pages are few a frame; what it draws is
  the pages made again under its dynamic casters.
* **The wind's pages made again less often** (a setting tried: one frame in 2 or 4 for the casters dynamic by their sway
  alone): no caster of the square or of the hay cart's orbit is (0 held), the same times; taken out.


# FellowEngine — milestone 260 report (the near band: no cascades while the camera turns)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0401.

Decision 0399's open point: the sun's cascades were drawn again whenever the camera turned, because a turn's new pixels
get their pages a few frames late (marked by the depth pre-pass, read back). In a game the camera turns all the time,
so the map's saving held only for a still camera.

* **The near band** (`shadows/virtual/near_band_ratio` 8, `near_band_levels` 5): the five levels under the coarse ones
  (1.6 to 25.6 cm texels) keep resident a square around the camera across the light, as far as a pixel may borrow its
  shadow from them while its own pages are missing (their texel at most eight times the pixel's): 3.7 m for the finest,
  60 m for the coarsest at 1080p; 151 pages over the square. Static casters only on the band's pages no pixel asks for
  (a page under a person is made again every frame); the page table marks them, and the soft shadows (decision 0400)
  do not borrow below their search level from them.
* **The cascades stay undrawn while the camera turns**: only a cut farther than half the band's finest reach (1.9 m at
  1080p) waits a frame for its band.
* lavapipe: a 180° turn over 3 000 scattered boxes, one frame after: the band 0.123 levels from the settled picture,
  the cascades standing in 0.125 — the same; 3 and 6 frames after 0.001 both.
* RTX, the camera orbiting the hay cart at 90°/s: the cascades skipped 952 frames of 960; GPU 12.82-14.08 →
  11.90-12.63 ms, the shadow passes 3.79-4.18 → 2.56-2.78 ms, the render thread 5.72 → 4.93-5.10 ms. A still camera
  pays nothing for the band. The cascades alone (the map off) are still cheaper on so fast an orbit (10.45-11.39 ms):
  the map draws many new pages a frame there.
* Pictures of the orbit with every frame drawn: the band (no cascades) against the cascades standing in 0.71-0.84
  levels on average — the cart's and the people's shadows the same.
* The regression suite 48/48 exact (the map off).

Tried and dropped (decision 0401): fewer new pages a frame while the camera moves (the orbit's frame the same at 512,
128 and 48), the wind's pages made again less often (no caster of these views sways alone). What the fast orbit pays
for is the pages made again under its dynamic casters.

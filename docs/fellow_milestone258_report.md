# FellowEngine — milestone 258 report (the virtual shadow map stands in for the cascades)

Status: **FINAL** (2026-11-28). Branch `fellow/geometry`. Decision 0399.

Decision 0396's open point: with the virtual shadow map on, the sun's four cascades were still culled and drawn every
frame, for the pixels whose pages had not arrived (they are marked by the depth pre-pass and read back a few frames
late). On the RTX that made the map a little dearer in shadow passes than the cascades alone.

* **Coarse pages** (`shadows/virtual/coarse_texel_size`, 0.5 m): the levels with texels of half a metre and more keep
  every page within the shadow's max distance resident, whatever the view asks for (static casters only; 166 pages
  over the square).
* **The cascades not drawn** (`shadows/virtual/replace_cascades`) while every coarse page is resident, the map has
  lasted 8 frames, the light is unturned and the camera still — within 2° and half a metre over 4 frames. The first
  version dropped them whatever the camera did: after a turn the new pixels' pages were missing for two frames and the
  coarse levels' half-metre texels lost small casters' shadows; with the stillness rule the pictures are the same as
  with the cascades (lavapipe: 0 differing pixels, still and 1-12 frames after a turn).
* **The fog and the smoke read the map**: the volumetric fog (the square's dust low over the town) and the gas
  volumes (the brazier's, the chimneys', the osteria's fire) had taken the sun's shadow from the cascades; both read the
  map's pages now (`fellow_vsm_volume_inc.glsl`).
* RTX, the square by day: shadow draws 2 837 → 1 805 a frame, the shadow passes 2.20 → 1.42 ms, GPU 9.80-9.86 →
  8.75-8.90 ms — 9.95 ms with the map off: the map is now faster than the cascades alone, and sharp at every distance.
  The render thread −0.55 ms (+0.17 ms over the map off). The demo's run and climb: GPU 8.27 → 7.26 ms, p95 10.41 →
  8.86 ms (the cascades skipped 1 192 frames of 1 200: its cameras move gently). Pictures within run-to-run noise.
* The regression suite 48/48 exact (the map off).
* **The showcase turns the map on** (`showcase/project.godot`): sharper shadows at every distance and a faster frame.
  The osteria gets a shadow-only slab behind its front, closing the millimetre gaps where the arches' reveals meet the
  room's wall (decision 0396's dashes of sunlight on its floor).

Next: hair.

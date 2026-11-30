# FellowEngine — milestone 292 report (the screen gather in outdoor shade; a screen trace before the field)

Status: **FINAL** (2026-11-30). Branch `fellow/geometry`. Decision 0434. The RTX 5070 Ti laptop (jobs m292a-e) and
lavapipe.

Milestone 291 found the screen gather's light in outdoor shade half a stop to a stop too dark against the path tracer
(Bistro's street, GI Arcade's gallery and shutters) while GI Lab's sunlit room was right. Where it goes, measured in the
same capture session (one reference for every arm):

* **Mostly the first bounce.** The gather without SDFGI's bounce against the path tracer's first bounce alone: the
  gallery and shutters −0.74, Bistro's street to −0.66, GI Lab's room +0.04. SDFGI's bounce feedback at 1 (the bench
  leaves Godot's 0.5) brightens the street and the arcade but lights GI Lab's room 0.74 stops too bright and its sealed
  box: not the cause.
* **The field's surface bias** (a ray stops within a cell of any surface) closes gaps narrower than two cells and ends
  rays grazing a floor: at 0.5 cells the gallery −0.68 → −0.39, the shutters −0.72 → −0.18, the darkest street camera
  −0.91 → −0.39 — and GI Lab's room +0.71, its sealed box three times as lit (light through its 10 cm walls). No bias is
  right for both.
* **A screen trace before the field** (`rendering/fellow/sdfgi/screen_gather_screen_trace`, new, 1.5 m, on with the SDF
  gather): each probe ray's first metres marched through the depth buffer, where the surfaces are where they are; a ray
  in front of every sample goes on into the field from there, one just behind a sample has hit that surface (SDFGI's
  voxel light there). Against the 16-bounce reference 0.35 → 0.34 stops off a pixel (the first bounce 0.35 → 0.32),
  better on 16 of 22 cameras, GI Lab's room better (0.19 → 0.17), no leak of its own; no measurable GPU time on Sponza.
  The gallery, the shutters and Bistro's darkest camera stay dark. SDFGI's debug view beside the direct light (job
  m293a, figure `docs/showcase/gi_arcade_sdfgi_voxels_m292.jpg`): the sunlit floor's voxel light is right; the arcade's
  folded curtains are voxelized as solid blocks filling the colonnade's openings — thin cloth in SDFGI's 0.2 m cells.
  Left out of the voxels (`gi_arcade.gd --arcade_curtains_gi=0`) the gallery is +0.76 stops too bright instead of −0.67:
  the cloth's real cover is about half.
* The showcase (its gather on) with the screen trace and without it (`climb_look.gd --setting=...:0`): the square by
  day, the brazier, the osteria from its door and inside by day and at night look the same (the frames' means within 1 %,
  the fires' flicker apart); the square's GPU time 10.29-10.51 against 10.23-10.39 ms.

## Checks

* The regression suite on lavapipe, the editor and the release template (the gather is not in it): 49 of 49 exact, the
  template identical to the editor build.

## Also seen

* The thin dark arcs on the osteria's walls (milestone 290) stay with the fireplace's shadow a cube's, every omni light's
  a cube's, without SDFGI and without the gather: geometry, not light (job m293c).
* GI Lab on lavapipe with the screen trace: the shader compiles, the views as before within a level, no artefacts.

## Next

1. Thin cloth (curtains, awnings, banners) in SDFGI's cells as partial cover (a ray passing a thin, double-sided
   surface's voxels with a probability) — for the showcase too (its awnings and banners are cloth).
2. The brazier's rain view's lost GPU (milestone 290).

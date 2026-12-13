# 0576 — the rainbow over surfaces: their distance read from the depth buffer as the other effects read it

Status: **KEEP** (a correction: FellowRain3D's bows over surfaces as decision 0134 describes them) · Branch
`fellow/geometry` · Code: `servers/rendering/renderer_rd/shaders/effects/fellow_rainbow_inc.glsl` · Check: the
regression suite (`rain` re-blessed in `base`, `render_thread` and `mobile`)

## Problem

Decision 0134 adds the bows to a surface in proportion to the rain between it and the camera:
`1 − 2^(−distance / 150 m)`, half of the bow on what stands 150 m away. Milestone 418 drew the bows on Compatibility
(decision 0575) with that formula, and its rain scene then showed both bows, faint, over the wet ground 5-15 m away
(2-7 % of the bow), where Forward+ and Mobile showed none.

Forward+'s and Mobile's pass read the distance wrong. The matrix that takes the pixel back to its position is the
inverse of the view projection with `set_depth_correction(true, true, false)`: reversed but not remapped, so that its
depth runs from -1 to 1. Every other FellowEngine effect with that matrix, and stock Godot's motion vectors, give it
`depth * 2 - 1`. The rainbow gave it the depth buffer's value as it is, 0 to 1. A surface 10 m away (depth about
0.005 with a 0.05 m near plane) came out 0.1 m away; every surface came out within 0.1 m, and its rain about 0.05 %.
No bow showed over any surface; the sky, which takes a fixed depth, was right.

The line is as old as the repository's history of the file (milestone 236), likely as the pass (milestone 34): the
pictures of rainbows since show the bows over the sky only.

## Change

`fellow_rainbow_inc.glsl` gives the matrix `depth * 2.0 - 1.0`. The direction to the pixel, which picks the bow's
colour, does not change (any depth along the pixel's ray gives it); only the distance, and so the rain in front of a
surface.

## Measurements

The suite's `rain` scene (lavapipe), Forward+ against its previous golden: 0.24 levels on average, 85 pixels more
than 16 levels off (22 at most): the two bows over the ground, faint. Mobile follows (1.15 levels from Forward+'s new
picture, none over 8). The suite's other scenes with a rain node (`ripples`, `snow`, `snow_patches`, `snow_tracks`) are
unchanged: no bow in them.

A surface 150 m away now gets half the bow, one at 1 km nearly all of it, facades 50-100 m down a street a fifth to a
third of it. Not seen on the RTX: no GPU this milestone.

The suite: 214 of 216 scenes (1 new: `rain` in `compatibility_linear_sky`; `rain` re-blessed in `base`, `render_thread`,
`mobile` and the four Compatibility groups that had it) identical to their goldens and `gi_cover` 1 level off in
0.08-0.1 % of its pixels in `base` and `sdfgi_gather` (SDFGI's known variation; in `sdfgi_gather` the release template's
too, 0.02 %); the release template's other pictures identical to the editor build's; no errors; 81 minutes.

## Decision

KEEP: decision 0134's design, as written. A scene that wants the bows over the sky alone has no setting for it.

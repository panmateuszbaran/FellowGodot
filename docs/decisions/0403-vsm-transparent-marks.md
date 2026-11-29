# 0403 — Transparent surfaces mark their virtual shadow map pages

Status: **KEEP**, on wherever the virtual shadow map is on · Branch `fellow/geometry` · Setting:
`rendering/fellow/shadows/virtual/mark_transparent` (on) · Code: `scene_forward_clustered.glsl` (`fellow_vsm_mark()`,
called in the transparent pass), `scene_forward_clustered_inc.glsl` (binding 60, `sc_fellow_vsm_mark_alpha()`),
`effects/fellow_virtual_shadow.{h,cpp}` (`mark()` and `read_requests()` apart, the request buffer and its
placeholder), `render_forward_clustered.{h,cpp}` (the requests read back after the transparent pass; binding 60; the
specialization bit `fellow_vsm_mark_alpha`) · Check: `showcase/tools/vsm_look.gd` (the view `glass`, `--move=1`),
`climb_look.gd` on the RTX

## Problem

Decision 0396's open point: the pages a view looks up are marked from the depth pre-pass, and transparent surfaces —
glass, water, the blended edges of hair — are not in it. Their pixels took the pages others had asked for, else a
coarser level's: since decision 0401 the near band's around the camera, which holds the static casters alone (a person's
shadow on the fountain's water missing there), beyond it the coarse levels' half-metre texels.

## Change

* The transparent pass's pixels mark the pages they look up, as the mark pass marks the pre-pass's (their level's pages
  under the filter and the normal offset, the soft shadows' search level's within the search radius), into the same
  request buffer — bound to the transparent pass as binding 60 (a placeholder buffer in the other passes), each bit
  read before it is set with an atomic or.
* The requests are read back after the transparent pass instead of right after the mark pass.

## Checks (lavapipe)

* `vsm_look.gd`, the view `glass` (added for this): towards the sun, a glass shelf 1.2 m up under a box 4 m over it;
  the box above the view, the ground under the shelf's light column behind the camera, the box swaying (`--move=1`, a
  dynamic caster). A page is a column across the light: an opaque pixel looking up the pages of the box's shadow on the
  glass would have to see the box, or the ground under the shelf. With the marks the box's whole shadow on the glass;
  without them only its far edge (the pages the box's shadow on the ground, at the bottom of the view, asked for at a
  finer level) — the rest takes the near band's static pages, without the box; the cascades alone draw it whole, blurred
  (`docs/showcase/vsm_transparent_m262.jpg`, left to right). 0.40 levels between the two on average, 9 089 pixels over 8,
  all on the shelf.
* The regression suite (the map off): 48 of 48 exact.

## Checks (RTX 5070 Ti Laptop, 1920 × 1080, the showcase)

* The square by day (two runs each): the transparent pass 0.090-0.092 → 0.152-0.155 ms, GPU 10.37-10.51 against
  10.33-10.46 ms — within the runs' spread; requested pages 132 both.
* The lab's glass slab a quarter metre over the ground under the swinging ball (the views `soft` and `top`, sharp and
  soft): the same pixels with and without — the ground under it, seen through it, asks for the same pages. Pictures of
  the osteria's door with every frame drawn: the same (the showcase's transparent surfaces — the fountain's water, the
  windows' glass — lie over or in front of opaque surfaces that ask for their pages).

## Decision

KEEP on: 0.06 ms for shadows that were missing wherever a transparent surface's light column is out of sight (a glass
roof seen from under it, water over a basin hidden by its rim, a pane in front of the sky).

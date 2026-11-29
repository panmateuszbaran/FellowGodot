# 0420 — The strands' depth written where they cover half the pixel

Status: **KEEP** (wherever `FellowHair3D.render_mode` is STRANDS) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/effects/fellow_strands_depth.glsl` (new), `effects/fellow_strands.{h,cpp}` (the
pass after the composite), `forward_clustered/render_forward_clustered.cpp` (`_fellow_render_strands`: the projection)
· Check: `bench/hair_check.gd --render_mode=strands --pane=1` on lavapipe

## Problem

Decision 0418's strands are composited over the colour buffer and wrote no depth. Everything drawn after them took the
pixels behind the hair for the scene behind it: the gas volumes and the transparent pass drew smoke, glass or particles
behind the hair over it, and TAA, which reprojects with the motion of the nearest depth in each 3 × 3, took the
background's (decision 0418 wrote the strands' motion into the pixels about them to make up for it). With a transparent
red pane 0.3 m behind the head (`--pane=1`), the hair before it was tinted red as if the pane were in front.

## Change

After the composite, a full-screen triangle over the strands' rectangle (depth test greater-or-equal, reverse Z; depth
write, no colour) writes the nearest strand's depth (its view depth through the depth buffer's projection) where the
strands' coverage is half the pixel or more.

## Checks (lavapipe, 960 × 540, `hair_check.gd`)

* `--pane=1`, the front view: the hair over the pane is brown, as the ribbons' (it was red-tinted).
  The pixels the strands cover only partly but write the depth of (0.5 to 1) keep what was behind them before the
  transparent pass: the background, not the pane, shows between strands at the hair's thin edges — a blue fringe
  against the red pane (figure: `docs/showcase/hair_strands_depth_m280.jpg`, the ribbons above, a crop on the right).
  Writing the depth only where the strands cover nearly all of a pixel would tint those pixels instead; the pane, a
  window or smoke behind thin hair is where it shows.
* Without the pane, against decision 0419's pictures: the still views within 0.01-0.04 levels on average (TAA's
  reprojection: its nearest depth is the hair's now), the head turning 0.13.
* The regression suite: see the milestone's report.

## Decision

KEEP: the gas volumes, the transparent pass, TAA and the depth of field see the hair where it covers half the pixel;
the partly covered pixels' fringe is the cost (no order-independent transparency here).

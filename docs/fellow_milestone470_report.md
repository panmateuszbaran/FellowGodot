# Milestone 470 — a first start shows its scene

23 December 2026 · decision 0626 · merged together with milestone 471

## What a player saw

With `skip_uncompiled_draws` on, a first start is playable within seconds, and what is not compiled yet is left out.
Pictures of the exported showcase on the RTX showed what that means: ten seconds in, heads of hair above an empty
plain; at 20 s boots and windows without people or walls.

## What changed

* An opaque surface whose pipeline is not compiled yet is drawn light grey by a small shader of its own, which the
  driver compiles in 0.6-0.9 s (a lit material's takes 13-15 s). Its own material takes over once compiled.
* The depth pre-pass and the colour pass agree on who draws what: no more black shapes in the first frames.
* Setting: `rendering/fellow/frame/skip_uncompiled_stand_in` (on; acts only with `skip_uncompiled_draws`, off by
  default).

## Measured

The square and its people stand in grey from the start instead of coming after 20-40 s. The first frame (13.5-15.4 s
with, 13.8 and 14.6 s without) and the last pipeline (113.5-118.7 s against 118.0 and 118.4) did not move.

The regression suite with the release template, on a build with decisions 0626 to 0628: 339 of 340 scenes identical;
`gi_cover` 1 level off on 0.08 % of its pixels in one of its two builds, SDFGI's known variation.

## Left

What the grey shader would draw in another shape stays out until compiled: terrains, alpha-cut leaves, transparent
surfaces. Milestone 471 draws them.

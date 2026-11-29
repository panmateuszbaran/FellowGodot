# 0409 — The smoke's ambient light: the sunlit ground's bounce, scattered on inside the smoke

Status: **KEEP** as an option (off; the showcase on) · Branch `fellow/geometry` · Setting:
`rendering/fellow/fluid/gas_ambient_bounce` · Code: `shaders/effects/fellow_gas_render.glsl` (MODE_TRACE's ambient),
`servers/rendering/renderer_rd/effects/fellow_gas.cpp` (`counts.w` bit 2) · Check: `climb_look.gd` on the RTX (the
square's chimney and brazier, the osteria's fire), the regression suite

## Problem

Decision 0408's open point. In a building's shade the gas is lit by the sky alone: the sky's radiance from six
directions (the one below the horizon the sky's own, dark), occluded by the smoke's density down to 35 %. The walls in
the same shade are lit by SDFGI — the sky, and the sunlit ground and walls bounced. So shaded smoke showed as a dark
silhouette against the sky (the square's chimney, a sixth of the sky's brightness); the showcase had made up for it with
six times the chimneys' `ambient_strength`.

## Change

With `gas_ambient_bounce`:

* the light from below is at least the ground's — lit by the sun (where it is above the horizon) and the sky, an albedo
  of a quarter — and the sides' lower halves see it too;
* the ambient light is scattered on inside the smoke as the sun's is (Wrenninge's octaves: each half as strong, through
  a third of the optical depth), instead of only attenuated by it.

Off by default (Fire Lab's and the regression suite's look); the showcase turns it on and its chimneys take twice the
sky's light instead of six times.

## Checks (RTX 5070 Ti Laptop, 1920 × 1080, the showcase)

* The square's chimney in the bell tower's shade (`docs/showcase/smoke_bounce_m267.jpg`: above off with six times the
  sky's light, below on with twice): a pale grey wisp, not the cloud-white puff six times would give with it on; the
  brazier's smoke whiter where shaded. With it on and the chimneys' factor 1 the plume is still brownish grey.
* Inside the osteria (the fire's smoke going up the flue): the same with and without.
* The regression suite (the setting off): 48 of 48 exact.

## Decision

KEEP as an option, on in the showcase.

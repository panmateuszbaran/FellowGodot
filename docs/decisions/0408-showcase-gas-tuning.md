# 0408 — The showcase's gas: the chimneys' smoke lit by the sky, one pressure V-cycle

Status: **KEEP** (the showcase's settings; the engine's defaults unchanged) · Branch `fellow/geometry` · Code:
`showcase/scripts/rooftops_fire.gd` (the chimneys' `ambient_strength` 6, every chimney's and the brazier's
`multigrid_cycles` 1) · Check: `climb_look.gd` on the RTX (`--gas_set`, `--gas_set_chimney`, `fluid/gas_profile_passes`)

## Problem

* The square's hero view: the right-hand chimney's smoke puffs dark, two-lobed plumes against the sky (the same with
  the cascades, milestone 255's pictures). The plume is in the bell tower's shade (the sun's shadow on the smoke off,
  it is lit and warm white), where the gas takes the sky's light alone — six directions of the sky's radiance, without
  the sunlit roofs' bounce or the smoke's own multiple scattering of it, occluded by its density down to 35 % — about a
  sixth of the sky's brightness behind it.
* The gas steps' passes timed (`fluid/gas_profile_passes`) at the hay cart: the pressure solve 1.25 of the steps'
  1.6 ms, 0.71 ms of it the brazier's alone (two multigrid V-cycles: some eighty small dispatches a step).

## Change

* The chimneys' smoke takes six times the sky's light (`ambient_strength` 6; tried 1, 3, 8: 8 a pale wisp, 3 still
  dark grey).
* The brazier's and the chimneys' pressure solve one V-cycle (`multigrid_cycles` 1) instead of two.

## Checks (RTX 5070 Ti Laptop, 1920 × 1080)

* Pictures of the square's chimney by day: the dark puffs become a pale wisp; at night (moonlit, against the dark sky)
  much as before (`docs/showcase/chimney_m266.jpg`: by day above, at night below; before on the left, after on the right).
* The brazier's flames and smoke with one V-cycle against two, four frames apart: as different as any two runs (the
  fire is chaotic), the same in kind.
* One V-cycle, two runs each: the square's gas steps 2.07-2.09 → 1.47-1.52 ms, its wall-clock frame 13.24-13.34 →
  12.61-12.93 ms; the hay cart's 1.46-1.50 → 1.12-1.14 ms, 13.41-13.56 → 13.22-13.34 ms.

## Decision

KEEP in the showcase. The engine keeps its defaults (Fire Lab's look and the regression suite's fire unchanged): the
gas's sky light without a bounce is the open point — a ground bounce or the smoke's multiple scattering of the ambient
would light shaded smoke without a per-volume factor.

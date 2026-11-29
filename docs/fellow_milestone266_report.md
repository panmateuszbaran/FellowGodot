# FellowEngine — milestone 266 report (the showcase's chimney smoke and its pressure solve)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0408 (the showcase's settings; the engine's
defaults unchanged).

* **The chimney smoke**: on the square's hero view the right-hand chimney puffed dark two-lobed plumes against the sky
  (the same with the cascades). Diagnosed on the RTX: with the sun's shadow on the smoke off it is warm white — it is
  in the bell tower's shade, where the gas takes the sky's light alone (six directions of the sky's radiance, occluded
  by its own density), about a sixth of the sky's brightness. The chimneys' `ambient_strength` 6 (1, 3 and 8 tried)
  makes it a pale wisp by day; at night, moonlit, as before (`docs/showcase/chimney_m266.jpg`).
* **The pressure solve**: the gas steps' passes timed (`fluid/gas_profile_passes`) at the hay cart — the pressure
  solve 1.25 of 1.6 ms, the brazier's 0.71 ms (two V-cycles, some eighty small dispatches a step). One V-cycle for the
  brazier and the chimneys: their flames and smoke the same in kind (four frames compared; the fire is chaotic); the
  square's gas steps 2.07-2.09 → 1.47-1.52 ms and its wall-clock frame 13.24-13.34 → 12.61-12.93 ms, the hay cart's
  1.46-1.50 → 1.12-1.14 ms.
* Also tried: stronger wind relaxation for the chimneys (`wind_rate` 1.5: the plume blown out of its box before it shows)
  and turbulence (no change to the dark lobes).

Open point: the gas's ambient light has no bounce from the sunlit surroundings; a ground bounce or the multiple
scattering of the sky's light would light shaded smoke without a per-volume factor.

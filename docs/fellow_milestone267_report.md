# FellowEngine — milestone 267 report (the smoke's ambient light bounced from the ground)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0409.

Milestone 266 had lit the showcase's chimney smoke with six times the sky's light; the cause was general: in a
building's shade the gas took the sky alone (six directions of its radiance, the one below the horizon dark), occluded
by its density, while the walls in the same shade have SDFGI's bounce.

* **`fluid/gas_ambient_bounce`** (off; the showcase on): the light from below at least the ground's, lit by the sun and
  the sky with an albedo of a quarter (the sides' lower halves see it too), and the ambient light scattered on inside
  the smoke as the sun's is (Wrenninge's octaves).
* RTX: the square's chimney a pale grey wisp with twice the sky's light (six with it on made a cloud-white puff; once,
  brownish grey); the brazier's smoke whiter where shaded; the osteria's fire the same
  (`docs/showcase/smoke_bounce_m267.jpg`).
* The regression suite 48/48 exact (off).

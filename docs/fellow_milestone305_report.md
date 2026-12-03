# FellowEngine — milestone 305 report (sized lights' diffuse as a sphere's)

Status: **FINAL** (2026-12-03). Branch `fellow/geometry`. Decision 0456. In the cloud only (lavapipe; the GPU not in use).

* **Stock's size term was in N·L too.** Decision 0453 replaced stock's handling of a sized light's highlight; the same
  term A (1 − the cosine of the light's angular radius) is added to N·L at every angle, so a sized light brightened
  everything it reached by A — a sphere above a surface's horizon lights it exactly as a point at its centre does.
  `rendering/fellow/lights/sphere_light_diffuse` (on) takes Unreal's sphere-light N·L: N·L above the horizon, a spline
  across it.
* **Against a reference** of 512 point lights spread through the light's ball (rough spheres and a floor, no specular):
  as bright as the reference (stock 0.8-3.5 % brighter everywhere), the mean error a third of stock's (0.70 against 2.18
  levels with the light near). The first reference was skewed (its points' radii followed their directions' index) and
  was redone before deciding.
* The osteria's chandelier (sized since milestone 303) lights the room a little less brightly than stock would have: by
  A, about 0.02-0.08 of N·L at the room's distances.

## Checks

* Lavapipe: the spheres and floor with the light far (2.2-2.8 m, radius 0.4) and near (1.2-1.9 m, radius 0.6), point,
  stock, sphere diffuse and the reference.
* The image regression suite with the release template: 56 of 56 as their goldens (`gi_cover` within its known one
  level, with and without the screen gather); `soft_lights` 0.37 levels darker on average, blessed
  in `base` and `sun_disk`; `sphere_off` (decisions 0453 and 0456 off) matching `stock_soft` exactly.

## Next

1. Job m303c on the RTX when the GPU may be used: the osteria with decisions 0453, 0454 and 0456.
2. From milestone 293's list: local lights' shadows the virtual way.

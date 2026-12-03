# FellowEngine — milestone 304 report (the sphere lobe for clearcoat; the sun's disk measured)

Status: **FINAL** (2026-12-03). Branch `fellow/geometry`. Decision 0455. In the cloud only (lavapipe; the GPU not in use).

* **Clearcoat's highlights of sized lights** had the same stock term as the base lobe's before decision 0453 (the light's
  size added to N·H): decision 0453's sphere lobe now draws them too, under its setting (on). Against 256 point lights
  on the light's disk: energy within 1-3 % (stock 1.3-1.7 times), the error in the spheres' crops 5-10 times smaller.
* **The sun's disk** (`rendering/fellow/lights/sun_disk_specular`, off): the same lobe for a directional light with an
  angular distance (the angle reaches the shading only with its soft shadows), the angular distance taken as the
  disk's diameter as Godot's class reference gives it. Against 256 omni lights on a disk 200 m away: at 2.5 degrees (the
  showcase's) stock's glints are 7-16 % too bright and wider, the disk's within 0.5-3.5 % and the right size — but a
  point light (no angle) is closer still, and rough surfaces move a little further from the reference. Left off: it
  would change every soft-shadowed sun's scene for glints a point light already draws better.
* The regression suite's `soft_lights` now has a glossy ball, a clearcoat ball and a soft-shadowed sun of 2.5 degrees;
  `sun_disk` runs it with the option on.

## Checks

* Lavapipe: the spheres of decision 0453 (roughness 0.03-0.7) under the sun and its 256-light reference; clearcoat
  spheres (clearcoat roughness 0-1) under a sized omni light and its reference; the mobile renderer compiles and draws
  both lobes; decision 0453's sized-light pictures unchanged by the refactor (0 levels).
* The image regression suite with the release template: 56 of 56 as their goldens (`gi_cover` within its known one
  level), the release template as the editor build (`gi_cover` with the screen gather within the same).

## Next

1. Job m303c on the RTX when the GPU may be used (the osteria with decisions 0453 and 0454 together).
2. From milestone 293's list: local lights' shadows the virtual way.

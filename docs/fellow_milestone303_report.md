# FellowEngine — milestone 303 report (sized lights' highlights as sphere lights; the osteria's chandelier sized)

Status: **FINAL** (2026-12-03). Branch `fellow/geometry`. Decisions 0453 and 0454. In the cloud (lavapipe); on the RTX 5070
Ti laptop one job of frames (m303a, before the GPU was given back).

* **The owner chose the chandelier's soft shadows** (0.8-0.9 ms at 1080p, milestone 301). The RTX's frames of the osteria
  (job m303a: inside at the default hour and at night, from the door at night, the player walking in at night; the
  chandelier a point and sized 0.84 m) show what the size gives — soft shadows of the people at the counter, the bottles,
  the hams, the benches — and what it broke: the bottles behind the counter turned into rows of saturated white bars.
* **Those bars were stock's highlights of sized lights** (decision 0453). Godot adds the light's size term (1 − the cosine
  of its angular radius) to N·H: a glossy surface's distribution peak, 1 / (π α²), spread over the light's whole
  reflection. `rendering/fellow/lights/sphere_light_specular` (on) gives omni and spot lights with a size Unreal's sphere
  lights instead: the representative point (the direction within the light's disk nearest the reflection vector) and the
  distribution normalized for the disk. Against a reference of 256 point lights spread over the light's disk, on glossy
  spheres: the highlights' energy within 1-5 % (stock 1.7-2.2 times), the mean error in their crops 8-13 times smaller;
  rough surfaces 8 % dimmer (stock 11 % brighter). Diffuse light, the sun, clearcoat and anisotropic lobes unchanged.
* **The chandelier sized by default** (decision 0454): 0.42 m, the ring's radius — Godot's size is the light's radius
  for both its soft shadows and its highlights, so decision 0432's 0.84 m (the ring's diameter) made a light twice the
  ring.

## Checks

* Decision 0453: four glossy spheres under a sized omni light on lavapipe — point, stock sized, sphere light, the
  256-point reference — and with the light in front and to the side; the regression suite.
* The image regression suite with the release template: 55 of 55 as their goldens (`gi_cover` within its known one
  level), the release template as the editor build; `soft_lights` changed (rough highlights 0.8 levels
  darker on average, at most 11; blessed after a look), its stock picture kept as `stock_soft`, `sphere_off` matching it
  exactly.
* Not seen: the osteria with the chandelier at 0.42 m and decision 0453's highlights together. The cloud's lavapipe runs
  out of memory on the showcase (killed after 160 s at 640 × 360); the RTX job is ready (`m303c`: the osteria's views and
  its GPU time, the chandelier as now against a point).

## Next

1. Job m303c on the RTX when the GPU may be used: the osteria's look with both decisions.
2. The sun's angular size has the same highlight term as stock's sized lights (decision 0453 left it: every scene with an
   angular distance would change).
3. From milestone 293's list: thin cloth as partial cover in SDFGI; local lights' shadows the virtual way.

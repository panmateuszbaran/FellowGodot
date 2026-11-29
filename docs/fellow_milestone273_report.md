# FellowEngine — milestone 273 report (micro-shadows from the lamps too)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0414 (its Later section).

* **Micro-shadows for the omni and spot lights** (`rendering/fellow/shading/micro_shadows`, milestone 272's setting):
  the material's AO reaches `scene_forward_lights_inc.glsl`'s light functions through a global (Forward+ only; the
  mobile renderer's shaders untouched), and the omni and spot lights' light is shadowed at grazing angles as the
  directional lights' is.
* RTX, the showcase at night: the lamps' light on the bell tower's base and the osteria's walls dark in the joints
  (the square 0.89 levels on average against 0.35 between two runs without; the osteria's door 1.58 against 0.38;
  inside the osteria within the fire's and the people's run-to-run differences; `docs/showcase/micro_shadows_lamps_m273.jpg`). The opaque pass inside the osteria
  2.917-2.920 ms without, 2.918 ms with; the square at night 3.39-3.42 ms without, 3.43-3.45 ms with.
* The night's last build played long on the RTX (the weather program 300 s, the demo 300 s, the night 180 s, every
  frame drawn): no errors in any log — the night's leak at exit (milestone 271) gone.
* The regression suite 48/48 exact (the setting off).

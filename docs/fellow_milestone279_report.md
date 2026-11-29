# FellowEngine — milestone 279 report (the strands under lamps)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0419. Run on lavapipe alone (no GPU).

* Milestone 278's strands were lit by the directional lights and the sky only. Now also by the omni and spot lights of
  the scene shader's buffers: for each hair the first eight whose range reaches its bounding sphere and whose cull mask
  has its layers, attenuated as the scene shader's (range, decay, cone), each with one tap of the positional shadow
  atlas (the omni light's dual paraboloid, the spot's projection) and the hair's deep opacity when it was made for that
  light. The ribbons' material is one function for every light in the shader now.
* `hair_check.gd` gained `--lamp_spot=1`, `--lamp_shadow=1` and `--lamp_block=1` (a board half way to the lamp over half
  the head). Ribbons against strands, an omni or a spot lamp 2 m away, the hair shadowing itself: the means within 1-5
  levels in every view; the board's shadow on the same strands in both.
* The regression suite: 49 of 49 exact (`hair_strands` too: the refactored shading gives the same bits). Figure
  `docs/showcase/hair_strands_lamp_m279.jpg`.
* Next: the GPU's time of both milestones on the RTX; the showcase's traced hair with the strands.

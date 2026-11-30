# FellowEngine — milestone 287 report (the hair's light calibrated)

Status: **FINAL** (2026-11-30). Branch `fellow/geometry`. Decision 0427. Run on lavapipe alone (no GPU).

* Milestone 286 left the showcase people's strands lighter than their cards. The first thing measured: FellowHair3D's
  light against a matte surface of the same colour, with a new check, `bench/hair_light_check.gd` (a card and a
  curtain of strands side by side, one light from in front, the side, above or behind; the linear tone mapper).
* Before: the hair 3.3 times as bright as the card lit from the front and 7.8 times from the side — its white lobe
  peaked at about five times a hair fibre's surface reflection, its coloured lobe at twice the diffuse light — and half
  the light from behind came through whatever stood between (behind a box, 40 % of it).
* Now (both render modes, which measure the same): the lobes a fifth and a quarter of what they were (1.1 times the
  card from the front, 2.4 from the side), the light from behind shadowed and attenuated as the light on the hair (0
  behind the box).
* Giulia from behind with the strands: the white patches on her lit side gone, as brown as her cards. Figure
  `docs/showcase/hair_light_m287.jpg`.
* The faces under a low side light: Marco's and Rosa's strands still lighter than their cards — Kajiya-Kay's diffuse
  lights strands across the light fully, the people have no self-shadow, and their cards render darker than their
  texture (their layers shading each other). The showcase's strands stay off.
* The regression suite: `hair` and `hair_strands` blessed (browner, the grey sheen gone); the other 47 exact; the
  release template's pictures the editor build's.

## Next

1. The people's strands: their colour against the cards' rendered colour (not the texture's), the self-shadow on the
   NPCs' hair (the deep opacity costs about 75 µs a head on one core), then the evaluation again.
2. On the RTX: `strands_bench.gd`; the people at play distances.

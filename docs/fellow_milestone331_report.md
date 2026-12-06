# FellowEngine — milestone 331 report (SDFGI's rays and walls thinner than a cell)

Status: **FINAL** (2026-12-06). Branch `fellow/geometry`. Decision 0483. In the cloud (lavapipe; the owner: "continue
without GPU"), then the showcase on the RTX (the owner: "use the GPU").

Milestone 329 left GI Rooms' corridor 0.69 stops bright in its first bounce alone. This milestone found why and what
it hid:

* **A wall thinner than a cell leaks** (GI Rooms' new `--corridor_wall`): the same corridor with its 10 cm walls and
  roof thickened outwards to 30 cm, the inside unchanged, has the path tracer's first bounce (0.0117 against 0.0128); at
  10 cm its far wall had 50 times the path tracer's light. A ray that ends at a cell takes the faces the distance
  field's gradient points along, and beside a wall thinner than a cell the gradient often points to the wall's far,
  sunlit side.
* **Decision 0483**: `sdfgi/hit_face` (0 by default: stock's) for the screen gather's and the probes' rays — 1 turns the
  gradient round where it faces away from the ray, 2 takes the faces towards the ray. 2 closes the corridor's leak but
  weighs a matte surface's light by the ray's cosine (GI Lab's room 0.77 stops darker); 1 halves the leak and darkens
  GI Lab's room 0.14 stops — its leaks had hidden the gather's deficit, as decision 0480's had.
* **The deficit is SDFGI's bounce feedback**: 0.5 by default, 1.0 the physical value, which decision 0434 rejected as
  0.74 stops too bright — through the leaks. With the visibility (0480), `hit_face` 1 and feedback 1.0 together:
  GI Rooms 1.48 → 0.80 stops off a pixel (the corridor 1.67 → 0.47, the doorway's room 2.43 → 1.59), GI Arcade 0.38 →
  0.27 (the shade under its awnings 0.2-0.3 stops nearer), GI Lab 0.15 → 0.15, the closet's and the sealed box's
  leaks a quarter and a half. Each piece alone makes some scene worse.
* FellowBench's new `--debug_draw=<n>` for captures (SDFGI's voxel view drew black on lavapipe at the bench's capture:
  not pursued).

* **The showcase on the RTX** (job m331a; `docs/showcase/gi_tight_m331.jpg`): the three together change it little — it
  has few walls thinner than a cell — and bring the osteria's door view and the square a little nearer the RTX's path
  tracer (1.00 → 0.92 and 0.33 → 0.31 stops off a pixel, in the pictures' luminance), for 0.06 ms of SDFGI's pass.

## Checks

* Lavapipe, 320 × 180, against sixteen path-traced bounces (one bounce for the first-bounce checks): the tables in
  decision 0483.
* The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one
  level).

## Next

1. The showcase with the three together (`bounce_probe_visibility`, `hit_face` 1, the Environment's feedback 1.0): its
   osteria and arcades against the path tracer, and the owner's eye — whether they become its defaults.
2. The path tracer's exposure against SDFGI's in the showcase (a stop apart from the osteria's door) before its pictures
   are a reference there.

# FellowEngine — milestone 332 report (the showcase with SDFGI's leaks closed)

Status: **FINAL** (2026-12-06). Branch `fellow/geometry`. Decision 0483 (its last paragraph). No engine change.

The owner's yes after job m331a's pictures (`docs/showcase/gi_tight_m331.jpg`): the showcase uses decision 0483's
three together.

* `showcase/project.godot`: `fellow/sdfgi/bounce_probe_visibility=true`, `fellow/sdfgi/hit_face=1`.
* The rooftops' Environment (`tools/build_rooftops.gd`, `rooftops/rooftops.tscn`): `sdfgi_bounce_feedback` 0.6 → 1.0
  (its `sdfgi_use_occlusion` on as before).

## Checks

* RTX, job m332a (milestone 331's build): the osteria inside, from its door and the square as the showcase now has
  them against job m331a's pictures with the three set from the command line — the door's 0.06 levels of 255 apart on
  average, the square's 0.28; inside 1.26, all of it the fire's flames and their flicker (they differ from run to run).
* Job m331a (decision 0483): the osteria's door view 1.00 → 0.92 and the square 0.33 → 0.31 stops from the RTX's path
  tracer in the pictures' luminance; SDFGI's pass +0.06 ms; the frame within its run-to-run spread.

## Next

1. The path tracer's exposure against SDFGI's in the showcase (a stop apart from the osteria's door) before its pictures
   are a reference there; the osteria inside path-traced (it did not finish in five minutes).

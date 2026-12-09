# 0529 — the kit's cars leave tracks in grass

Status: **KEEP** (tools) · Branch `fellow/geometry` · Code: `tools/fellow_agent/proto/proto.gd` (`P.car()`) · Check: a
car driven across `P.grass`, with its pushers and without; the racing example on Forward+ and Compatibility; the selftest

## Problem

The prototyping kit's grass (`P.grass`, milestone 358) parts round its characters, enemies and balls, and a ball leaves
a path lying down behind it (milestone 363, decision 0520). Its car (`P.car`, milestone 360) had no pusher: driven
across a meadow, it went through the grass as if the grass were not there. Every renderer can now part and trample the
kit's grass (decisions 0521-0525), so a car on any of them can leave tracks.

## Change

`P.car()` puts a `FellowFoliagePusher3D` at each rear wheel, "TrackLeft" and "TrackRight": radius 0.32 m (the tyre's
0.34 m less a little), 0.25 m above the car's origin (the wheel's hub sits at 0.34 m), `trample` 1.0. The front wheels
run in the same tracks, so two pushers are enough. A car without grass around costs only the pushers' own update: the
stamps are pressed into the trample texture only where the car went (a few cells a frame), and nothing is drawn
differently without plants that read them.

The parting is limited to the eight pushers nearest the camera (the renderer's limit); trampling is not, so every car's
tracks are pressed, whether its pushers are among the eight or not. The racing example's four cars have eight pushers.

## Measurements

The cloud container, lavapipe, 960x540: a car driven for 2 s (6 m) across a 15 x 30 m patch of `P.grass` (1 800
clumps), seen from behind; the same steps with the car's two pushers freed before the start.

* With the pushers: two lines of flattened clumps behind the rear wheels; 1 961 pixels differ from the run without
  pushers, all inside the car's path (a box of 294 x 195 pixels converging on the car). No engine error.
* Compatibility (llvmpipe): the same tracks, no error.
* The racing example (four cars, no grass): its play steps pass on Forward+ and Compatibility, no error; the selftest
  passes, 65 of 65.

## Decision

KEEP: a ball's path and a car's tracks now come from the same node; a game made with the kit shows them without extra
code.

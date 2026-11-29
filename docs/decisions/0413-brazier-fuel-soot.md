# 0413 — The brazier's fuel and soot

Status: **REJECT** (no change) · Branch `fellow/geometry` · Showcase: `showcase/scripts/rooftops_fire.gd` (the brazier's
gas and emitter; `--gas_set_brazier=`, `--emit_set_brazier=` — `fuel` now sets the emitter's base fuel too, which the
rain and the restocking scale) · Check: `climb_look.gd` on the RTX (the square by day, three frames 40 apart, every
frame drawn)

## Problem

Milestone 269's look at the night's work: the brazier's smoke a large white cloud over the square in one of its states,
its flames taller than the people round it.

## Tried

On the RTX, the square by day, the brazier's corner cropped (three frames 40 apart each):

* the soot (the smoke a unit of burning fuel leaves) 0.6 → 0.3 and 0.15: the plume thinner and more transparent;
* the smoke's density 4 → 2, its dissipation 0.25 → 0.6: thinner, shorter;
* the emitter's fuel 2.2 → 1.4 and 1.0 (with the soot at 0.6 and 0.3): the flames lower (about half a metre at 1.0),
  but the cooler plume rises slower and lingers as a wider grey cloud drifting downwind.

In these frames none of them reads as clearly better than the brazier as it is: a light grey plume over a lively fire.
The large white cloud of milestone 269's picture is one of the fire's states (a new log flaring), not the usual one.

## Decision

REJECT: the brazier stays as it is. The tools' `fuel` override is kept (a test can set the base fuel the rain and the
restocking work from).

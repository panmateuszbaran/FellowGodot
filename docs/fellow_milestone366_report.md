# FellowEngine — milestone 366 report (the wind's sheen on Mobile and Compatibility)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0523. The cloud container; no GPU.

## What

The last visible difference between the three renderers' wind: Forward+ lightens a plant where it bends
(`wind_sheen`), which is what shows the gusts rolling over a meadow. Mobile and Compatibility now do the same — a
varying from the vertex shader (Mobile's location 10, free, so the materials' own varyings keep theirs) and the albedo
multiplied before the lighting (Compatibility's after its conversion to linear).

## Measured (lavapipe and llvmpipe)

A meadow in a 6 m/s wind, `wind_sheen` 0.6 against 0: the grass's mean brightness +3.4 % on Forward+, +3.3 % on
Mobile, +3.5 % on Compatibility. Mobile's meadow without a wind identical to milestone 365's build.

## Checks

* The regression suite: Forward+'s `meadow` identical; `mobile/meadow` and `compatibility/meadow` re-blessed, looked at
  beside Forward+'s.
* `foliage_push.gd` gained `--sheen`.

## Next

The prototyping kit on the Compatibility renderer (what a web export would use).

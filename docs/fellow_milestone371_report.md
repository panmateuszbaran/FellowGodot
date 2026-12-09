# FellowEngine — milestone 371 report (Mobile's and Compatibility's goldens)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0528 (tools). The cloud container; no GPU.

## What

The regression suite checks the meadow exactly on Mobile and Compatibility. Since lavapipe and llvmpipe render the
same picture every run, those renderers can have exact checks of the code they share with Forward+:
* the `mobile` group adds `lights`, `materials`, `water` and `light_function`, and now runs in full precision
  (decision 0524), which re-blessed the meadow;
* the `compatibility` group adds `lights` and `materials`.

The goldens were looked at.

## Checks

* The two groups take 87 s (+49 s), with no engine errors.
* The editor check after milestones 364-370: one error, the audio driver's, as before.

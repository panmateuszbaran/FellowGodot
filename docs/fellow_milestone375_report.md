# FellowEngine — milestone 375 report (gas volumes drawn on the Mobile renderer)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0532. The cloud container; no GPU.

## What

The Mobile renderer simulated FellowEngine's smoke and fire but did not draw them. A campfire or a burning crate was
its light on the ground and nothing above it. Now Mobile draws them.

* **The trace.** It is Forward+'s compute pass, unchanged, lit by the same code. That code (`_fellow_rt_lighting()`)
  moved from Forward+ into the shared base renderer.
* **The composite.** Forward+ writes it into the colour buffer as a storage image. Mobile's colour buffer is an
  attachment on tilers, so there the composite is a fragment shader (`fellow_gas_composite.glsl`). It uses the same
  depth-weighted upsampling, blended as colour × transmittance + light.
* **Mobile's frame.** A frame with a gas volume no longer merges the transparent pass and the post-processing into the
  opaque pass. The gas is drawn between the opaque pass and the transparent one, before the screen texture's copy, as
  on Forward+.
* **Not on Mobile.** The smoke's shadow on the scene, which Forward+ puts in its depth pre-pass; Mobile has none.
* **Warnings.** They now name Compatibility alone. The composite shader is made for Godot's shader baker.

## Checks

* **The suite's fire scene against Forward+'s golden** (lavapipe, full precision): 1.34 → 0.79 levels mean
  difference, and 2 067 → 380 pixels more than 16 levels off. What remains is the plume's shadow on the ground.
  `mobile/fire` is a new golden.
* **A burning log** (FellowBurnable3D in a FellowGasVolume3D, 1280x720): flames, plume and glowing char as on Forward+,
  but for the shadow. No error, and the old "simulated but not drawn" line is gone.
* **The whole suite passes** (84 scenes). Mobile's frames without gas and all of Forward+'s are unchanged.

## Next

* Measure on a phone what a frame with smoke costs: the opaque and transparent passes split, and one more full-screen
  pass.
* On Compatibility gas is neither simulated nor drawn. Its simulation is compute, which Compatibility lacks.

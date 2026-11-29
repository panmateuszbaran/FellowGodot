# FellowEngine — milestone 277 report (the mobile renderer compiles the people again)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0417.

* Checking the Mobile and Compatibility renderers after milestone 273 (its change to the light functions is shared with
  Mobile): the showcase under Mobile logged four shader compile errors, with milestone 269's binary as well — a material
  with subsurface transmittance (the people's skin) defined the transmittance's parameters in the light functions,
  which the mobile shader's calls leave out. The mobile shader no longer defines it: no errors, the square drawn with
  its people (without the transmittance there, as its calls meant).
* The Compatibility renderer still fails on the showcase's façade shader (`textureQueryLod` is high-end only): the
  showcase's, not the engine's.
* The regression suite 48/48 exact.

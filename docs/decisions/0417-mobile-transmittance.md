# 0417 — The mobile renderer: subsurface transmittance left undefined

Status: **KEEP** (a fix: the mobile renderer only) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/forward_mobile/scene_forward_mobile.glsl` · Check: the showcase under the Mobile
renderer on the RTX (`--rendering-method mobile`), the Forward+ square against the binary before

## Problem

Checking that milestone 273's change to `scene_forward_lights_inc.glsl` (shared with the mobile renderer) left the Mobile
renderer compiling: the showcase's square under it logged four "Error compiling Fragment shader" — `light_compute`: no
matching overloaded function — with this night's binary and with milestone 269's alike. A material with subsurface
transmittance (the people's skin) defines `LIGHT_TRANSMITTANCE_USED` in the mobile shader, which adds the transmittance
to the light functions' parameters, while the mobile shader's calls leave it out ("not supported here").

## Change

The mobile shader no longer defines `LIGHT_TRANSMITTANCE_USED`: the functions and their calls agree, and such a material
draws there without the transmittance, as the calls always meant.

## Checks (RTX 5070 Ti Laptop)

* The showcase's square under the Mobile renderer, the people in view: no errors in the log (four shader compile errors
  before); the square drawn with its people.
* Forward+ (another shader): the square against the binary before, 0.27 levels on average — the gas's and the
  fountain's run-to-run differences.
* The regression suite (Forward+): 48 of 48 exact.

## Decision

KEEP. The Compatibility renderer still fails on the showcase's façade shader (`textureQueryLod`, high-end only): the
showcase's own, not the engine's.

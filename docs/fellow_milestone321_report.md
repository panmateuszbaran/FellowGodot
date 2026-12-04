# FellowEngine — milestone 321 report (a sun's light function)

Status: **FINAL** (2026-12-04). Branch `fellow/geometry`. Decision 0473. In the cloud (lavapipe); no GPU for now.

Milestones 319-320 gave omni, spot and area lights light functions through their textures. Godot's directional lights
have no projector, yet a sun's light function is the commonest: a forest's dappled shade over a path, clouds' shadows
drifting over a landscape (the gap analysis after milestone 320 put it next).

* **Decision 0473**: `FellowLightFunction3D`, a child of a DirectionalLight3D — a texture repeated over the light's
  plane every `size` metres, drifting by `scroll` (the renderer's time), blended in by `strength`, multiplied into the
  light in the opaque passes' directional loop. Its place on the plane is computed in doubles and wrapped, so it holds
  far from the origin. Any texture, a SubViewport's included. A setup in the FellowEngine menu and two warnings.

## Checks

* Lavapipe (`benchmarks/tools/light_function/sun_function.gd`): a sun straight down over a floor seen from above,
  against the texture sampled by hand: mean error 0.19 % of the light, the largest 1.07 % (seams included); the same
  with the texture from a SubViewport; scrolling 0.253 m in half a second at 0.5 m/s.
* The editor check: the setup without a warning; three new warning cases.
* The regression suite's new scene `sun_function` (a canopy's dappled shade; the same picture in two runs).
* The image regression suite with the release template: 69 of 69 as their goldens.

A first build lit nothing: the node asked `get_base()` of the light, which Light3D never sets (it gives the server its
light directly); `get_light_rid()` is the light's.

## Not done

* The fog's and the GI's sun light without the function; the Mobile renderer; a second directional light's function.
* The RTX: the fetch's cost not timed.

## Next

1. On the RTX when it may be used: milestone 314's two decisions in the osteria, then 315-321's costs.
2. The local maps' shadow passes (0.6 ms more than the atlas's in the osteria).
3. Areas not worked on since m293: GI's thin geometry and small rooms, hair as strands by default, vegetation near the
   camera.

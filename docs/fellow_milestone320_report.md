# FellowEngine — milestone 320 report (a screen's light)

Status: **FINAL** (2026-12-04). Branch `fellow/geometry`. Decision 0472. In the cloud (lavapipe); no GPU for now.

Milestone 319 let a light's projector be a SubViewport (light functions). A screen — a television, a monitor, a
cinema's — lights the room with its picture: Godot's AreaLight3D takes a texture for that, but copied into the area light
atlas once, frozen.

* **Decision 0472** (`rendering/fellow/area_light_atlas/dynamic_textures`, on): an area light's ViewportTexture or
  AnimatedTexture is copied into the area light atlas before each view's 3D render, with its blurred mip chain made
  again by the atlas's own code for one texture (taken out into a function of its own). AreaLight3D takes such
  textures in the inspector without a warning.

## Checks

* Lavapipe (`benchmarks/tools/light_function/light_function.gd --light=area`): an area light whose texture is a pattern
  switched at frame 60, given as a SubViewport and as an AnimatedTexture: the same pixels as the ImageTexture's at
  frames 50-80, the switch's frame included; the setting off (stock): the floor dark.
* The regression suite's new scene `screen_light`: a panel showing a SubViewport's moving colours and an area light
  with the same texture lighting a dark room; the same picture in two runs.
* The image regression suite with the release template: 68 of 68 as their goldens.

## Not done

* The blur's temporary textures are made and freed each frame (as the atlas makes them once a rebuild); keeping them is
  the next step if the RTX shows a cost.

## Next

1. On the RTX when it may be used: milestone 314's two decisions in the osteria, the profiled lights' and the dynamic
   textures' cost.
2. The local maps' shadow passes (0.6 ms more than the atlas's in the osteria).
3. Areas not worked on since m293: GI's thin geometry and small rooms, hair as strands by default, vegetation near the
   camera.

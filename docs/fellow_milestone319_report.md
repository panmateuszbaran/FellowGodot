# FellowEngine — milestone 319 report (light functions)

Status: **FINAL** (2026-12-04). Branch `fellow/geometry`. Decision 0471. In the cloud (lavapipe); no GPU for now.

Unreal's lights take a light function: a material that shapes and animates their light — caustics under a pool's
lamps, a flame's flicker, a turning gobo, leaves' shadows. Godot's lights have a projector texture (and decals their
textures), copied into the decal atlas once, when it is made: a SubViewport's or an AnimatedTexture's content froze at
its first picture (on lavapipe the light dark), and Godot warned against them.

* **Decision 0471** (`rendering/fellow/decal_atlas/dynamic_textures`, on): the atlas's proxy textures (ViewportTexture,
  AnimatedTexture) are copied into their places again before each view's 3D render, with their places' mipmaps made
  again from them — after the SubViewports the view shows were drawn, so the frame's own picture. A light function is a
  SubViewport drawing a canvas shader. OmniLight3D, SpotLight3D and Decal take such textures in the inspector, without
  a warning. The fog's and the GI's projectors (milestones 316-317) follow.

## Checks

* Lavapipe (`benchmarks/tools/light_function/light_function.gd`): a spot light and an omni light over a floor at a slant,
  their projector a pattern switched at frame 60, given as a SubViewport and as an AnimatedTexture: the same pixels as
  the same pictures given as ImageTextures at frames 50-80, the switch's frame included. With the setting off (stock)
  the SubViewport's light is dark. A first version, copying when the atlas was brought up to date (each frame's first
  render), was a frame late for SubViewports.
* The regression suite's new scene `light_function`: caustics from a canvas shader, an AnimatedTexture switched after
  the atlas was made, a decal of the SubViewport; the same picture in two runs.
* The image regression suite with the release template: 67 of 67 as their goldens.

## Not done

* A light function for directional lights (Godot's have no projector).
* The RTX: the copies' cost (a draw a texture and a mipmap level) not timed.

## Next

1. On the RTX when it may be used: milestone 314's two decisions in the osteria, the profiled lights' cost.
2. The local maps' shadow passes (0.6 ms more than the atlas's in the osteria).
3. Areas not worked on since m293: GI's thin geometry and small rooms, hair as strands by default, vegetation near the
   camera.

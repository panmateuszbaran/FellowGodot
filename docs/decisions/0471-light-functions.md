# 0471 — Light functions: a SubViewport (or an AnimatedTexture) as a light's projector, copied every frame

Status: **KEEP** (`rendering/fellow/decal_atlas/dynamic_textures`, on; changes the image only where a light's projector
or a decal's texture is a ViewportTexture or an AnimatedTexture) · Branch `fellow/geometry` · Code:
`storage_rd/texture_storage.*` (`fellow_update_dynamic_decal_atlas()`: the atlas's proxy textures copied into their
places, their places' mipmaps made again), `effects/copy_effects.*` (`fellow_copy_atlas_region()`),
`renderer_scene_render_rd.cpp` (before a view's 3D render), `scene/3d/light_3d.cpp`, `scene/3d/decal.cpp` (the
textures allowed, the warnings), `servers/rendering/fellow_settings*` · Check: `benchmarks/tools/light_function/` on
lavapipe against the same pictures as ImageTextures; the regression suite's new scene `light_function`

## Problem

Unreal gives a light a *light function*: a material that modulates its light by direction and time — water's caustics
under a pool's lights, a flame's flicker, a slowly turning gobo, leaves' shadows swaying on a wall. Godot's lights have a
projector, a texture, and decals have textures, both copied into the decal atlas — once, when the atlas is made. A
ViewportTexture (a SubViewport drawing anything, a canvas shader say) or an AnimatedTexture is therefore frozen at
its first content (on lavapipe: nothing, the SubViewport not drawn yet — the light dark); Godot warns that they cannot
be used and leaves them out of the inspector's choices.

## Change

`rendering/fellow/decal_atlas/dynamic_textures` (on; read every frame): when the atlas is made, each of its textures that
is a proxy (a ViewportTexture's, an AnimatedTexture's) is remembered; before each view's 3D render (not a reflection
probe's) those are copied into their places again — an omni light's through the panorama-to-paraboloid copy — and their
places' mipmaps made again, each mipmap's place from the same place in the one above it (the same bilinear average as
the whole atlas's mipmaps). A proxy whose size changed has the atlas made again. The copy happens before the view's
render, after the SubViewports it shows were drawn (Godot draws a viewport's children first): the frame's own picture.
OmniLight3D, SpotLight3D and Decal take a ViewportTexture or an AnimatedTexture in the inspector and no longer warn
against them with the setting on. The volumetric fog's and the GI's projectors (decisions 0468, 0469) read the same
atlas.

## Measurements

Lavapipe, `light_function.gd`, 640 × 360: a spot light pointing down (and an omni light, its projector a panorama) over
a floor seen at a slant (the projector's mipmaps read), its projector a 128-pixel pattern — coloured stripes, switched to
a checker at frame 60 — as an ImageTexture (the reference: a new texture, the atlas made again), as a SubViewport
drawing it with a TextureRect, and as an AnimatedTexture of the two:

| | frames 50, 60, 61, 62, 80 against the ImageTexture's |
|---|---|
| spot light, SubViewport | the same pixels, every frame (the switch seen in the same frame) |
| spot light, AnimatedTexture | the same pixels |
| omni light, SubViewport / AnimatedTexture | the same pixels |
| spot light, SubViewport, the setting off (stock) | 14 000 pixels off (the light dark: the SubViewport's first, empty content) |

A first version copied when the atlas was brought up to date (the frame's first render): a frame late for a
SubViewport, drawn after it (frame 61: 14 000 pixels off); now before each view's 3D render.

The regression suite's new scene `light_function` (base): a spot light's caustics drawn by a SubViewport's canvas shader
(animated by TIME at the suite's fixed frame rate), an omni light's AnimatedTexture switched after the atlas was made, a
decal of the same SubViewport; the same picture in two runs. The whole suite with the release template: 67 of 67 as their goldens.

RTX (job m323a, milestone 323): the osteria inside with the chandelier's projector a 128 × 256 SubViewport drawing a
flicker every frame (`climb_look --light_fn=1`): 9.36 ms a frame on the GPU against 9.40 without — nothing measurable.

## Decision

KEEP, on: a light's projector can be anything a SubViewport draws, as Unreal's light functions; scenes without such
textures are as before. Not done: a light function on a directional light (Godot's directional lights have no
projector).

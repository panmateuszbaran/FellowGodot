# 0472 — A screen's light: a SubViewport (or an AnimatedTexture) as an area light's texture, copied every frame

Status: **KEEP** (`rendering/fellow/area_light_atlas/dynamic_textures`, on; changes the image only where an
AreaLight3D's texture is a ViewportTexture or an AnimatedTexture) · Branch `fellow/geometry` · Code:
`storage_rd/texture_storage.*` (`fellow_update_dynamic_area_light_atlas()`; the blurred mipmaps of one place,
`_area_light_atlas_make_mipmaps()`, taken out of the atlas's making unchanged), `renderer_scene_render_rd.cpp` (before a
view's 3D render), `scene/3d/light_3d.cpp` (AreaLight3D: the textures allowed, the warning), `fellow_settings*` ·
Check: `benchmarks/tools/light_function/light_function.gd --light=area` on lavapipe against the same pictures as
ImageTextures; the regression suite's new scene `screen_light`

## Problem

A television, a monitor, a cinema's screen, an advertising board light the room in front of them with their picture's
colours, which change with it. Unreal's rect lights take a source texture for this; Godot 4.7's AreaLight3D takes an
`area_texture` (its light integrated over the rectangle by LTC, from a mip chain of the texture blurred for the
surface's roughness), copied into the area light atlas — once, when the atlas is made. Decision 0471 made the decal
atlas follow a ViewportTexture or an AnimatedTexture every frame; the area light atlas still froze them (on lavapipe:
the room dark, the SubViewport not drawn yet), and Godot warned against them.

## Change

`rendering/fellow/area_light_atlas/dynamic_textures` (on; read every frame), as decision 0471 for the decal atlas: an
area light texture that is a proxy (a ViewportTexture's, an AnimatedTexture's) is remembered when the atlas is made;
before each view's 3D render (not a reflection probe's) it is copied into its place again and its place's blurred
mipmaps made again — by the atlas's own code for one texture, taken out into a function of its own, so that its
mipmaps are the ones the atlas would make. A proxy whose size changed has the atlas made again. AreaLight3D takes such
textures in the inspector and no longer warns against them with the setting on. SDFGI's and VoxelGI's area lights read
the same atlas.

## Measurements

Lavapipe, `light_function.gd --light=area`, 640 × 360: an AreaLight3D of 1.6 × 1 m standing on a floor's far side
facing the camera, its texture a 128-pixel pattern switched at frame 60, as an ImageTexture (the reference: the atlas
made again), as a SubViewport drawing it, and as an AnimatedTexture: at frames 50, 60, 61, 62 and 80 the SubViewport's
and the AnimatedTexture's pictures are the ImageTexture's, every pixel. With the setting off (stock): 121 700 pixels off,
the floor dark.

The regression suite's new scene `screen_light` (base): a dark room, a panel showing a SubViewport's canvas shader
(moving bands of colour, animated by TIME at the suite's fixed frame rate) and an area light in front of it with the
same SubViewport as its texture; the floor, the walls and a box lit by its colours; the same picture in two runs. The
whole suite with the release template: 68 of 68 as their goldens.

RTX: not timed (no GPU for now). The cost is the texture's copy and its blurred mip chain (a Gaussian blur a level,
7 levels, into temporary textures made and freed, as the atlas's own code does) before each view's 3D render, for each
such texture: more than a projector's copy; a texture of a few hundred pixels is the size to use.

## Decision

KEEP, on: a screen lights the room with its picture, as Unreal's rect light with a source texture. Open: the blur's
temporary textures kept from frame to frame instead of made and freed (the atlas's code makes them once a rebuild;
a frame's worth of them now).

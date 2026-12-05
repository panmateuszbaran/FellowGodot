# 0473 — A directional light's light function (FellowLightFunction3D)

Status: **KEEP** (a node that does nothing unless a scene contains it) · Branch `fellow/geometry` · Code:
`modules/fellow_world/fellow_light_function_3d.*` (the node), `servers/rendering/rendering_server*.h`,
`servers/rendering/storage/light_storage.h`, `storage_rd/light_storage.*` (`fellow_light_set_function()`; the frame's
light function in `update_light_buffers()`), `forward_clustered/render_forward_clustered.*` (its data in the
implementation data, its texture at binding 65), `scene_forward_clustered{,_inc}.glsl` (the directional light loop),
`modules/fellow_editor/fellow_editor_plugin.*` (the setup) · Check: `benchmarks/tools/light_function/sun_function.gd`
on lavapipe against the texture sampled by hand; the editor check; the regression suite's new scene `sun_function`

## Problem

Decisions 0471-0472 gave omni, spot and area lights light functions through their projectors. Godot's directional
lights have no projector, and a sun's light function is the commonest of all in Unreal: a forest's dappled canopy shade
over a path, clouds' shadows drifting over a landscape (FellowEngine's volumetric clouds cast their own, but not every
scene has them), a lattice's pattern from far away. The gap analysis after milestone 320 put it next.

## Change

`FellowLightFunction3D`, a node made a child of a DirectionalLight3D: a `texture` repeated over the light's plane (its
local +X and +Y) every `size` metres, drifting by `scroll` metres a second (the renderer's time: no work a frame for the
node), blended in by `strength`. The node hands it to the light (`RenderingServer::fellow_light_set_function()`, a
FellowEngine call); the frame's first directional light with one has it (with FellowEngine on): its plane's axes are
carried into view space over the tile's size, and the camera's place on them is computed in doubles and wrapped (the
texture repeats, so only the fraction matters: no loss of precision far from the origin). In the opaque colour passes
the directional light loop multiplies that light's colour by the texture sampled there, repeated, with its mipmaps,
through its sRGB view (binding 65; white without one). The light's shadow, colour and energy apply as before. Any
Texture2D: a seamless NoiseTexture2D, an ImageTexture, a ViewportTexture (bound as it is each frame). Warnings for a
node not under a DirectionalLight3D and for one without a texture; a setup in the FellowEngine menu (a sun with a
seamless cellular noise, 12 m a tile, drifting).

## Measurements

Lavapipe, `sun_function.gd`, 512 × 512: a sun pointing straight down over a white floor seen from above, its light
function 64 × 64 grey levels from a formula, 4 m a tile. The floor with it over the floor without it against the texture
sampled by hand at (x / 4, -z / 4) (bilinear, repeated, in linear values): mean error 0.19 % of the light, the largest
1.07 % (65 536 pixels, the tiles' seams among them); the same with the texture drawn by a SubViewport. Scrolling at
0.5 m/s, the pattern moved 0.253 m between frames 60 and 90 (0.25 expected; a pixel is 0.014 m).

The editor check: the setup added without a warning and undone; the three new warning cases. The regression suite's new
scene `sun_function` (base): a canopy's dappled shade from a seamless cellular noise over a floor, a wall and posts with
their shadows; the same picture in two runs. The whole suite with the release template: 69 of 69 as their goldens.

RTX (job m323a, milestone 323): the osteria from its door by day, the sun given drifting clouds (`climb_look
--sun_function=1`: on the surfaces, in the fog and in SDFGI's light): 9.59 ms a frame on the GPU against 9.45 without;
with the fog's off 9.60. Within the measure's floor: the same frame from the door with nothing in it using milestones
315-324, 9.29 ms with m313a's build and 9.45 with this one.

## Decision

KEEP: a sun's dappled canopy shade or drifting clouds' shadows from a texture, as Unreal's light functions on a
directional light. Not done: the volumetric fog's and the GI's sun light (they see the sun without its function), the
Mobile renderer, a second directional light's function in the same frame.

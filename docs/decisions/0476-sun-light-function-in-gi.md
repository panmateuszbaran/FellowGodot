# 0476 — A sun's light function in SDFGI's light (the bounce light under a canopy)

Status: **KEEP** (under decision 0469's `rendering/fellow/lights/projectors_in_gi`, on; changes the image only of a
scene with a FellowLightFunction3D and SDFGI) · Branch `fellow/geometry` · Code: `renderer_rd/environment/gi.{h,cpp}`
(`_fellow_gi_light_function()`: the function's data in a directional light's area-light fields, its texture at the
direct-light pass's set 1, binding 2), `storage_rd/light_storage.h` (`fellow_light_get_function()`),
`shaders/environment/sdfgi_direct_light.glsl` (the directional light) · Check:
`benchmarks/tools/light_function/sun_gi.gd` on lavapipe with `benchmarks/tools/ies/ies_gi_compare.py`; the regression
suite's new scene `sun_gi`

## Problem

Decisions 0473 and 0474 gave a sun a light function on surfaces and in the fog: a canopy's dappled shade on the ground,
its shafts in the fog. SDFGI's light still came from the bare sun: under a canopy that lets a fifth of the light through,
the bounce light was the open sky's — the walls and the shade under the trees lit as if no canopy were there, brighter
than the ground they face.

## Change

SDFGI's direct-light pass multiplies a directional light's function into its light, as decision 0469 does for omni and
spot lights' projectors and under its setting: for the first directional light with a function (one texture, as the
colour passes), the light's +X and +Y axes over the tile's size, carried into the pass's space (its y scaled by
`y_mult`), with the scroll's offset wrapped in doubles, in the area-light fields directional lights leave unused, and
the strength in the projector rectangle's first (written 0 for every other light); the texture repeated with its
mipmaps at the pass's set 1, binding 2 (white without one), read at the cell's place at the mip whose texels are the
cell's size. Lights whose bake mode is Dynamic (the default; their light made again as the cascades are updated, the
function's drift following at that pace); a static light's light is made once and stays without its function. Not
VoxelGI (its light is made again only when a light moves, so a drifting function would freeze).

## Measurements

Lavapipe, `sun_gi.gd`, 640 × 360: a room of a floor and three walls open above, a sun from the side (the floor and one
wall in its light, two walls and a strip of floor in shade), SDFGI, no ambient light, the linear tonemapper, after 150
frames. A uniform function of half the light (188 in 8-bit sRGB: 0.503 linear) against no function, over 84 088 pixels:

| | the setting off (the GI without the function) | **on** |
|---|---|---|
| every pixel | 0.673 (p5 0.501, p95 1.000) | **0.5016 (p5 0.495, p95 0.507)** |
| pixels in the sun | 0.516 | **0.502** |
| pixels lit by the bounces alone (25 894) | 1.000 | **0.501 (p5 0.492, p95 0.509)** |

A checker of full and a fifth of the light (`--pattern=1`): the shaded walls lit by the bounce of the light the checker
lets through (darker with the setting on).

The regression suite's new scene `sun_gi` (base): a court of white walls and a red one under a sun with stripes of light
and shade (a pergola's). The whole suite with the release template: 71 of 71 as their goldens (`gi_cover` within its
known one level).

RTX (job m323a, milestone 323, this milestone's build): from the osteria's door with the sun's clouds — the surfaces',
the fog's and SDFGI's together — 9.59 ms a frame against 9.45 without: within the measure's floor: the same frame from
the door with nothing in it using milestones 315-324, 9.29 ms with m313a's build and 9.45 with this one.

## Decision

KEEP, on (with decision 0469's setting): the ground's shade, the fog's shafts and the bounce light agree. Not done:
VoxelGI, the Mobile renderer.

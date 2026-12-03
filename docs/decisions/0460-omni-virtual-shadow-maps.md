# 0460 — Omni lights' shadows through six virtual maps

Status: **KEEP** (under decision 0459's option `rendering/fellow/shadows/virtual/local_lights`, off) · Branch
`fellow/geometry` · Code: `servers/rendering/renderer_scene_cull.cpp` (`_fellow_vsm_local_update()`: an omni light's six
slots), `servers/rendering/fellow_virtual_shadow.h` (`VSMLocalMap::face`, 32 maps), `scene_forward_lights_inc.glsl`
(`light_process_omni()`), `shaders/effects/fellow_virtual_shadow.glsl` (a face's square), `render_forward_clustered.cpp`,
`storage_rd/light_storage.cpp` · Check: `benchmarks/tools/spot_vsm/ --omni=1` on lavapipe against the atlas at 8192; the
regression suite's `vsm_local/pos_cache` (a cube-shadowed and a paraboloid-shadowed omni light)

## Problem

Decision 0459 gave spot lights virtual maps. Omni lights are the showcase's local lights (the osteria's lamps and
fireplace, the square's lanterns): their shadows are a cube drawn into the atlas as two paraboloids, or two paraboloids
drawn directly — by default one square of 1024 texels a side for the whole sphere around the light, Godot's PCF over
several. A lattice of 2 cm bars 2 m under an omni light casts a blur.

## Change

Under `shadows/virtual/local_lights`, each shadowed omni light without a size gets six maps, one for each face of its cube
(+X, −X, +Y, −Y, +Z, −Z in the light's space; the −Z face is the light's own camera), each a 90° view with decision 0459's
pages, mips and passes. The maps are 32 a view now (an omni light takes six in a row; the nearest lights first, a light
that finds no room keeps the atlas). The marking takes a face's square, not a cone. The colour passes pick the face of the
light-space axis the point lies farthest along (the point taken into the −Z face's space) and read it as a spot light's
map; a bilinear comparison of four texels, the atlas where a page is missing.

Tried: a box filter two texels wide (the sun's map's) in place of the bilinear comparison, for less aliasing where the
mip's texels are the pixels' size — further from the atlas at 8192 in every view, spot and omni (the lattice's 3.71 →
4.76 mean); kept bilinear.

## Measurements

Lavapipe, 960 × 540, the omni light 3.2 m over a floor with a fence of 3 cm slats, a lattice of 2 cm bars 1.2 m up and two
rows of thin poles, frame 60; the colour difference against the atlas at 8192 texels (mean · 99th percentile · pixels
over 16 levels):

| view | stock (the atlas's default) | **six virtual maps** |
|---|---|---|
| the lattice's shadow | 13.9 · 133 · 21.2 % | **3.9 · 95 · 6.2 %** |
| the fence's shadow | 5.5 · 115 · 7.9 % | **1.9 · 72 · 2.7 %** |
| poles' shadows crossing the cube's faces | 5.0 · 100 · 8.1 % | **2.4 · 85 · 3.5 %** |
| the whole yard, wide | 1.0 · 42 · 1.5 % | 1.3 · 55 · 1.6 % |

No seam where the poles' shadows cross from one face to the next. In the wide view the 3 cm slats are smaller than the
mip's texels (the pixels' size), so their shadow aliases where the atlas's at 8192 is finer: a little further than stock's
blur on average. 41-73 pages a view; at rest none drawn. The scene cull's update: 1.0-1.2 ms with the casters still
drawn, 0.31 ms at rest for the six maps (0.16 ms for a spot light's one) on this CPU — every map's table and the
instances' boxes each frame; to trim.

The regression suite: `vsm_local/pos_cache`'s cube and paraboloid omni lights now through their maps (2 % of the
pixels, shadows' edges sharper), blessed after a look; everything else unchanged.

## Decision

KEEP under the option: omni lights' shadows as sharp as spot lights'. Next: sized lights' soft shadows through the pages
(the osteria's chandelier), then the atlas left undrawn where the maps serve, and the update's cost.

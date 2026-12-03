# 0459 — Spot lights' shadows through virtual maps of their own

Status: **KEEP as an option** (`rendering/fellow/shadows/virtual/local_lights`, off, read every frame; changes the image:
sharper spot shadows; `shadows/virtual/local_pool_size`, 4096) · Branch `fellow/geometry` · Code:
`servers/rendering/fellow_virtual_shadow.h` (`VSMLocalFrame`, the requests' store), `servers/rendering/renderer_scene_cull.*`
(`_fellow_vsm_local_update()`), `servers/rendering/renderer_rd/effects/fellow_virtual_shadow.*` and
`shaders/effects/fellow_virtual_shadow.glsl` (`MODE_MARK_LOCAL`), `forward_clustered/render_forward_clustered.*`
(`_fellow_vsm_local_*`, bindings 61-62), `scene_forward_clustered.glsl` (`fellow_vsm_local_shadow()`, the pages' pass),
`scene_forward_lights_inc.glsl` (`light_process_spot()`), `storage_rd/light_storage.*` (a spot light's map in its
LightData's `pad[0]`) · Check: `benchmarks/tools/spot_vsm/` on lavapipe against the atlas at 8192; the regression suite's
`spot_shadows` and group `vsm_local`

## Problem

A spot light's shadow comes from one rectangle of the positional shadow atlas: by default 1024 texels a side (the 4096
atlas's first quadrant split in four), whatever the light's cone and wherever the camera is. A 50° spot light 9 m from
the floor's centre spreads them over 22 m — 2 cm texels — and Godot's PCF filters over several: a fence of 3 cm slats or
a lattice of 2 cm bars casts a grey smear, and a thin pole's shadow fades out. The sun has had virtual shadow maps since
decision 0396; milestones 269, 273 and 293 put local lights the same way first on their lists.

## Change

`rendering/fellow/shadows/virtual/local_lights` (off). Each shadowed spot light without a size, the nearest to the
camera first (at most 16 a view), gets a map: its shadow camera's square view (the cone's angle), 8192 texels a side at
mip 0 in 64 × 64 pages of 128 texels, and six coarser mips down to one page. As the sun's map:

* **Marking**: after the depth pre-pass a compute pass takes each pixel's position into each map; inside the light's cone
  and range, the mip whose texel is about the pixel's size (`shadows/virtual/lod_bias` added) and the pages its filter
  and normal offset reach are marked, as bits read back a few frames later.
* **Pages**: the scene cull allocates the pages asked for in a pool of their own (`local_pool_size`, 4096 texels a side:
  1024 pages, 64 MB; the coarse mips first, at most `max_new_pages_per_frame` a frame; full, the pages asked for longest
  ago evicted) and draws a page when it is new or a caster over it changed: a static caster changed or gone (the shadow
  caches' events), a dynamic one (moved within `directional_cache_static_frames`, or never cached: skinned, animated)
  where it is and where it was last frame. Drawn pages are kept.
* **Passes**: per map and mip, a pass per 16 × 16 region of pages to draw, through the light's camera with its frustum
  cut to the region (the atlas's spot passes' culling and winding); its casters those whose box falls in the region.
  Each fragment writes 1 / its depth along the light into its texel's page with an atomic max (float bits; 0 none), where
  its page is drawn this frame.
* **Lookup**: a spot light with a map (its LightData's spare `pad[0]` the map + 1) takes its shadow from the finest
  resident mip at or above the one the pixel asks for: a normal offset of 1.5 texels (more at grazing angles), a texel's
  depth bias, a bilinear comparison of the four nearest texels. Where no such mip is resident (the first frames, a
  region just turned to), the shadow atlas, which is still drawn.

A light that moves or turns, or changes its cone or range, starts its map over: the atlas until it stops. A light with a
size keeps the atlas's soft shadows (PCSS). Forward+, one view, no MSAA, the depth pre-pass on, not in reflection probes
or views under 320 × 240 (the sun's map's conditions).

## Measurements

Lavapipe, 960 × 540, `benchmarks/tools/spot_vsm/`: a 50° spot light 9 m from a floor with a fence of 3 cm slats 3 cm apart,
a lattice of 2 cm bars 10 cm apart 1.2 m up and poles of 4 cm 13 m from the light; the colour difference against the
atlas at 8192 texels a side (a 16384 atlas, one shadow per quadrant), the frame after 40:

| view | stock (1024) mean · 99th percentile · pixels over 16 levels | **virtual map** |
|---|---|---|
| the fence's shadow, close | 15.9 · 158 · 17.8 % | **1.8 · 65 · 3.0 %** |
| the lattice's shadow | 12.4 · 140 · 15.6 % | **2.3 · 73 · 4.0 %** |
| the poles' shadows, far | 0.42 · 10 · 0.7 % | **0.13 · 0 · 0.2 %** |

The slats and bars apart and as sharp as in the 8192 atlas, the poles' shadows lines to their ends (stock: grey smears,
faint dashes). The views ask for 12-75 pages (the wide view 12: mip 4, its texels the pixels' size); at rest no page is
drawn; a ball moving through the light draws 2 pages a frame, its shadow where the reference's is (0.74 levels off on
average, no trail); a second spot light gets its own map (0.56). The regression suite: `spot_shadows` (new, in `base`:
stock's atlas) and the group `vsm_local` (`spot_shadows`, and `pos_cache`'s spot light with its hidden pillar and moved
crate) blessed after a look; every other picture unchanged with the option off.

Not measured: the GPU time (no GPU in use this milestone). The marking pass costs a loop over the maps per pixel, each
page drawn a pass of its casters; the atlas is still drawn. The CPU's update reads every instance's box once per frame
for the maps (the sun's scan's way).

## Decision

KEEP as an option, off: the first step of local lights' virtual shadow maps. Next: omni lights (six maps a light),
sized lights' soft shadows through the pages, and the atlas left undrawn where the maps cover the view; then the RTX.

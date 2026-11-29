# 0399 — The virtual shadow map stands in for the cascades

Status: **KEEP**, on wherever the virtual shadow map is on (`shadows/virtual/enabled`, off by default) · Branch
`fellow/geometry` · Settings: `rendering/fellow/shadows/virtual/coarse_texel_size` (0.5 m),
`rendering/fellow/shadows/virtual/replace_cascades` (on) · Code: `servers/rendering/renderer_scene_cull.cpp`
(`_fellow_vsm_update`: the coarse pages; `_fellow_vsm_can_replace_cascades`; the cascades' culling and passes skipped,
`Cull::Shadow::fellow_skip`), `servers/rendering/fellow_virtual_shadow.h`, `render_forward_clustered.cpp`
(`fellow_vsm_marks`, the header's flags), `scene_forward_clustered.glsl` (`fellow_vsm_shadow`: the coarse levels'
fallback), `shaders/fellow_vsm_volume_inc.glsl` (new: the map read by volumes), `volumetric_fog_process.glsl` and
`environment/fog.{h,cpp}`, `fellow_gas_render.glsl` and `effects/fellow_gas.{h,cpp}` · Check:
`showcase/tools/vsm_look.gd` (`--settle_first`, the view `back`), `climb_look.gd` on the RTX

## Problem

Decision 0396's open point: with the virtual shadow map on, the sun's four cascades were still culled and drawn every
frame, for the pixels whose pages were not resident (the first frames, a page not allocated yet). On the RTX the
square's shadow passes went from 1.45 to 2.03 ms with the map on: the map's own passes on top of the cascades' — the
time a virtual shadow map should save (Unreal draws no cascades beside it).

The cascades cannot simply go: the pages a view asks for are marked by its depth pre-pass and read back a few frames
late, so after a turn or a cut the new pixels have none, and the cascades shaded them.

## Change

* **Coarse pages kept** (`coarse_texel_size`, 0.5 m). The levels whose texel is at least that many metres keep every
  page within the shadow's max distance of the camera resident (a disc across the light), whatever the view asked for:
  with 12 levels of 2 mm and a max distance of 200 m, 73-88 pages (levels 8-11), allocated first. They hold the static
  casters only (a dynamic caster is not drawn on them: a page under a dynamic caster is made again every frame, and the
  coarse pages, 65-520 m wide, lie under every person on a square; their own pixels are a kilometre or more away, the
  rest a fallback). They are kept only for a view whose pages
  are marked, and once the map has lasted two frames (a light turning every frame starts the map over each frame: its
  coarse pages would be drawn each frame for nothing).
* **The cascades not drawn** (`replace_cascades`) while the map covers the view: every coarse page resident the last
  frame, the map at least 8 frames old, the light unturned, the camera within 2° and half a metre of where it was over
  the last four frames. Their casters are not culled, their passes not drawn, their transforms still set; the
  directional shadow cache's cascades are let go (drawn again, they are rebuilt).
* **The volumes read the map too.** The volumetric fog and the gas volumes' smoke had taken the sun's shadow from the
  cascades (the showcase's dust low over the town is a fog volume, its shafts under the roofs; the brazier's and the
  chimneys' smoke). Both now read the map where it has the page (`fellow_vsm_volume_inc.glsl`: one texel's highest
  caster against the point, faded as the cascades' volumes fade it, on the level a froxel or a trace pixel asks for,
  else a coarser one): the cascades where they are drawn and the map has no page, no shadow where they are not drawn
  and nothing has (beyond the map's max distance, where the cascades fade it out anyway).
* **The shader's fallback.** A pixel whose own pages are missing takes a coarser level's; the coarse levels stand in
  only where the cascades are not drawn (a bit in the map's header) — where they are drawn, they are the finer
  fallback, as before.

## Checks (lavapipe)

* `vsm_look.gd`, five views (row, near, far, top, room) settled 16 frames: the cascades skipped from the ninth frame on;
  the pictures the same as with them drawn (0 differing pixels).
* A turn: settled on the row, then turned round (`back`, 3 000 scattered boxes the row did not see), pictures 1, 3, 6
  and 12 frames after: 0 differing pixels against the cascades drawn. Without the camera's stillness rule (the first
  version) the first two frames after the turn lost the boxes' shadows (the coarse levels' half-metre texels and a
  texel's bias hide a half-metre box's shadow): 22 466 pixels different, the error against the settled picture 1.91 →
  2.57 levels; from the third frame the same.
* The rooftops' square (`weathering_look.gd --lite=1`, its fog volume and the osteria's smoke reading the map): 26
  pixels within a level of the cascades drawn, the osteria's room 5 261 pixels up to 6 levels (transparent surfaces:
  they mark no pages, and take the coarse levels for the cascades).
* The image regression suite (the map off): 48 of 48 scenes exact.

## Checks (RTX 5070 Ti Laptop, 1920 × 1080, the showcase; the map on with the cascades kept and replaced, alternating)

* The square by day with its people (14 s after 4 s, two runs each): the cascades skipped 1 072 frames of 1 080 (all
  but the first eight). Shadow draws 2 837 → 1 805 a frame (the map off: 1 919); the shadow passes 2.20-2.23 →
  1.42 ms (the map off: 1.67 ms); GPU 9.80-9.86 → 8.75-8.90 ms (the map off: 9.95 ms); the render thread 4.10-4.17 →
  3.56-3.59 ms (the map off: 3.40 ms).
* The demo's run and climb (20 s, its cameras following the climber): skipped 1 192 frames of 1 200 — the cameras move
  less than the stillness rule's bound. GPU 8.27 → 7.26 ms, p95 10.41 → 8.86 ms, the render thread 4.24 → 3.35 ms;
  shadow draws 2 290 → 1 117.
* Pictures: the square kept against replaced differs as two runs with the cascades kept differ (pixels over 24 levels
  4 600-4 700 against 3 893: the smoke's simulation); the demo every 30th frame: 0.20-0.31 levels on average, at most
  505 pixels over 24 levels (the dust's haze in a street), the shadows the same.

## Decision

KEEP on with the map: the same pictures, and the virtual shadow map now costs less than the cascades alone did — on the
RTX the square's frame 9.95 ms without it, 8.75-8.90 ms with it. Open: the cascades are still drawn through fast turns
and cuts (marking the pages on the GPU in the frame that shades them, as Unreal does, would end that). The map stays off
by default in the engine (it changes the image); the showcase turns it on from this milestone (`showcase/project.godot`),
with a shadow-only slab behind its osteria's front (`rooftops_osteria.gd`: decision 0396's millimetre gaps where the
arches' reveals meet the room's front wall; on the RTX's views of the osteria no dashes either way).

## Later (milestone 259)

The RTX pictures above came from image runs that drew only the frames they saved (`climb_look.gd` without
`--draw_all=1`): the map's pages, marked by drawn frames and read back a few frames late, never arrived, and the
cascades shaded both pictures. With every frame drawn (decision 0400): the square by day, the sharp map against the
cascades 5.15 levels on average (the map's sharper shadows), the soft map 4.05.

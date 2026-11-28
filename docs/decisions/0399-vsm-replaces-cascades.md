# 0399 — The virtual shadow map stands in for the cascades

Status: **KEEP**, on wherever the virtual shadow map is on (`shadows/virtual/enabled`, off by default) · Branch
`fellow/geometry` · Settings: `rendering/fellow/shadows/virtual/coarse_texel_size` (0.5 m),
`rendering/fellow/shadows/virtual/replace_cascades` (on) · Code: `servers/rendering/renderer_scene_cull.cpp`
(`_fellow_vsm_update`: the coarse pages; `_fellow_vsm_can_replace_cascades`; the cascades' culling and passes skipped,
`Cull::Shadow::fellow_skip`), `servers/rendering/fellow_virtual_shadow.h`, `render_forward_clustered.cpp`
(`fellow_vsm_marks`, the header's flags), `scene_forward_clustered.glsl` (`fellow_vsm_shadow`: the coarse levels'
fallback) · Check: `showcase/tools/vsm_look.gd` (`--settle_first`, the view `back`), `weathering_look.gd --timing=1`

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
  the last four frames, no volumetric fog in the environment (it reads the cascades). Their casters are not culled,
  their passes not drawn, their transforms still set; the directional shadow cache's cascades are let go (drawn again,
  they are rebuilt).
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
* Timings: see below.

## Decision

KEEP on with the map: the same pictures, the cascades' work gone while the camera is still or moving slowly. Open:
the cascades are still drawn through turns and cuts (marking the pages on the GPU in the frame that shades them, as
Unreal does, would end that); the cost on the RTX is not measured (the owner: no GPU for now).

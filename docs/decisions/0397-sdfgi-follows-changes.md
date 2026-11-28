# 0397 — SDFGI follows the scene: lit windows at night, moved objects

Status: **KEEP as an option (off)** · Branch `fellow/geometry` · Settings: `rendering/fellow/sdfgi/follow_changes`,
`follow_interval` · Code: `servers/rendering/fellow_gi_follow.h`, `renderer_scene_cull.cpp` (`_fellow_gi_log`,
`_fellow_gi_changes_for_view`, `_update_instance`), `renderer_rd/environment/gi.cpp`
(`SDFGI::fellow_note_changes`, `SDFGI::update`)

## Problem

The owner's next step after the sun's shadows: GI at night — the light of the fire and of the windows bounced. The
showcase's GI is SDFGI with its screen gather (decision 0308). Stock SDFGI voxelizes a cascade (its geometry's albedo
and emission) when the camera first places or scrolls it, and never again. So when night falls on the square and the
houses' windows light (their glass's emission rises, `rooftops_night.gd`), the cascades keep the windows as they were
by day: dark. A lab (a wall with three emissive windows over a ground, at night): the windows lit before SDFGI started
light the ground warmly; lit 30 frames later, nothing — only the bloom around them. The same for anything static that
moves (a door, a cart pushed), appears or is removed: its old light stays until the camera carries the cascade away.

## Change

* **The scene cull logs the GI geometry's changes.** An instance SDFGI voxelizes (GI mode Static, not skinned: those
  move every frame, stock's way stays) that is moved, added or removed, or whose material changes (an update that can
  change its shadow, decision 0222: a material's parameters, its mesh), logs its box before and after
  (`Scenario::fellow_gi_changes`, numbered). One that changes again within 30 frames (moving, or a material animated
  by a script) is put off and logged once it has stayed put for 30 frames: a continuous change is one refresh, not one
  a frame.
* **Each view's SDFGI marks the cascades the boxes touch stale** (given the changes since that view's last render,
  before `sdfgi_update`; all of them when changes were forgotten — a view not drawn for 600 frames).
* **Stale cascades are voxelized again**, the finest first, one at most every `follow_interval` frames (8), never
  while a cascade scrolls; a cascade the scroll voxelizes whole is no longer stale. It is stock's whole-cascade update
  (its distance field, occlusion, light relit at once); its probes keep their history, so the change fades in over
  SDFGI's convergence instead of popping.

## Checks (lavapipe)

* The lab: windows lit at frame 30 with the setting on: the ground's warm light as with the windows lit from the start
  (4 cascades voxelized again, 12 changes logged).
* The rooftops' square (`weathering_look.gd --lite=1`, night falling at 0.3 s over 0.5 s, 140 frames): the lit
  windows and arches now warm the facades round them and the ground before the osteria; and the day's bounce, which
  the stale cascades had kept on the walls at night, is gone (the blue in the difference: mean +1.4 levels over the
  osteria's view, up to 75 around a window).
* The regression suite (off): exact.

## Decision

KEEP as an option (off): it changes the image wherever the scene changes after SDFGI placed its cascades.

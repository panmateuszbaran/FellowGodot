# 0397 — SDFGI follows the scene: lit windows at night, moved objects

Status: **KEEP as an option (off)** · Branch `fellow/geometry` · Settings: `rendering/fellow/sdfgi/follow_changes`,
`follow_interval` · Code: `servers/rendering/fellow_gi_follow.h`, `renderer_scene_cull.cpp` (`_fellow_gi_log`,
`_fellow_gi_allowed`, `_fellow_gi_material_changed`, `_fellow_gi_changes_for_view`, `_update_instance`),
`renderer_rd/storage_rd/material_storage.cpp` (`_fellow_gi_parameters_changed`), `renderer_rd/environment/gi.cpp`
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
  move every frame, stock's way stays) logs its box when it is added (once placed) or removed or hidden; when it is
  moved or its material or mesh changes (an update that can change its shadow, decision 0222) its box before is kept,
  and once it has stayed put for 30 frames the boxes it had and its box then are logged as one
  (`Scenario::fellow_gi_changes`, numbered, with the first frame drawn with the change): a move, a door swinging, a cart
  pushed is one refresh when it is done, not one a frame.
* **A material's parameter values.** A value set on a material (an emission's energy, a colour, the interior windows'
  lamp share) is written into its uniform buffer in place, and stock tells no one: its users draw it from the buffer.
  With the setting on, a spatial material whose values changed tells its users, once its values have stayed put for 30
  frames (a lamp fading in, the night falling over 20 s: told once, at the end), that it changed for SDFGI's sake alone
  (`Fellow::material_change_is_gi_only()`): the scene cull logs their boxes as they are, the renderers ignore it (no
  instance update, no shadow cache event).
* **What is not logged.** An instance logged three times within 600 frames is quiet at its fourth change, for 1800
  frames (a door swung again and again, a lamp switched on and off by a script): its changes are put off and logged as
  one when that ends, or when it leaves its scenario. Instances under a metre (their own box) are not logged (a bird, a cup, a barrel: too
  small to change SDFGI's light noticeably, and often moving), nor particles (their boxes follow the weather). An instance added is logged once placed, not as a change of its own; its first frames' updates
  (its materials' uniform sets made after it was placed, before it was drawn) carry the same first frame drawn and are
  not logged.
* **Each view's SDFGI marks the cascades the boxes touch stale** (given the changes since that view's last render,
  before `sdfgi_update`; all of them when changes were forgotten — a view not drawn for 600 frames), except a cascade
  voxelized in or after the change's first frame drawn (it holds the change already).
* **Stale cascades are voxelized again**, the finest first, one at most every `follow_interval` frames (8), never
  while a cascade scrolls; a cascade the scroll voxelizes whole is no longer stale. It is stock's whole-cascade update
  (its distance field, occlusion, light relit at once); its probes keep their history, so the change fades in over
  SDFGI's convergence instead of popping.

## Checks (lavapipe)

* The lab (`emission_energy_multiplier` from 0 to 6 at frame 30): off, the ground in front of the windows 10.4 levels
  at frame 90 (only the bloom); on, the change logged at frame 61 (its values still for 30 frames) and the 4 cascades
  voxelized again by frame 85: the ground 41.8 at frame 90, 46.8 at frame 120 — the windows lit from the start 48.2.
  Raised over 20 frames (30-50): one log at frame 81, the same 4 cascades. Lit from the start with the setting on:
  no cascade voxelized again (the startup's changes all older than the cascades).
* The rooftops' square (`weathering_look.gd --lite=1`, night falling at 0.3 s over 0.5 s, 140 frames): the lit
  windows and arches now warm the facades round them and the ground before the osteria; and the day's bounce, which
  the stale cascades had kept on the walls at night, is gone (the blue in the difference: mean +1.4 levels over the
  osteria's view, up to 75 around a window).
* The regression suite (off): exact.

## Checks (RTX 5070 Ti Laptop, 1920 × 1080, the showcase's square with its people)

* The first version (milestone 256's first run: boxes under half a metre left out, a change logged at once and again
  when it stayed put): the night falling over 20 s, 124 cascades voxelized again in 26 s, about five a second all
  along — the frame's p95 10.6 → 13.9-14.1 ms (a cascade voxelized again is a spike of about 4 ms). A run with
  `--verbose` named them: the square's birds, each landing logged with its box merged along its flight (0.6 m birds,
  32 m boxes). Instances are now judged by their own box (under a metre left out), particles are left out.
* Now: the night falling (26 s, two runs each, off and on alternating): 12 cascades voxelized again (8 in the first
  second as the scene comes up, 4 when the windows' lamp share has stayed put 30 frames after the night has fallen:
  the town's houses and the city's logged then, 74 changes); GPU 9.63-9.85 → 9.85-10.06 ms, p95 11.52-11.57 →
  11.46-11.61 ms, the render thread 3.38-3.47 → 3.39-3.56 ms. The square by day (14 s after 4 s): 8 cascades in the
  first second, none after; GPU 8.86-9.60 → 8.77-10.19 ms, p95 9.87-10.55 → 9.77-12.04 ms (the laptop's first round
  hotter: the second round's pair 8.86 / 8.77 ms, p95 9.87 / 9.77). No cost at rest.
* The night's pictures (frame 1500, the square across and the osteria's door at 1080p): the windows' light on the
  facades is too small at these distances under the night's exposure to show (0.97 levels darker on average, the
  smoke and the people's places otherwise).

## Decision

KEEP as an option (off): it changes the image wherever the scene changes after SDFGI placed its cascades.

## Rejected

* **Voxelizing again the changed box only** (stock's scroll updates a slab of a cascade): SDFGI's distance field and
  its occlusion are computed over the whole cascade after any voxelization, so a box costs most of a cascade; and its
  light is relit whole anyway.
* **Every material notification as a change** (stock's): the values written in place are the frequent case (scripts
  animating parameters) and stock sends nothing for them; making them full instance updates would invalidate the
  shadow caches (decision 0222) as well.

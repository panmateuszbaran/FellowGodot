# 0432 — Persistent instance data: a written list that overflowed; the osteria's chandelier without its shadow

Status: **KEEP** (a crash fixed; the showcase) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/forward_clustered/render_forward_clustered.cpp` (`_fellow_persistent_check()`,
`_fellow_persistent_map()`) · Showcase: `showcase/scripts/rooftops_osteria.gd` (`_hanging()`, `_commit()`'s
`p_shadow`, `chandelier_size`; tools: `--chandelier_size=`) · Check: `climb_look.gd --program=osteria` on the RTX 5070
Ti laptop (1080p), the editor relinked with a linker map (`linkflags=/MAP`) to name the crash's functions; the
regression suite on lavapipe

## Problem

The osteria at night on the RTX (milestone 290's look at the showcase): the iron chandelier's light — one omni light for
its ring of six candles, a point at the ring's centre with shadows — threw hard shadows across the room: its four rods
and ring as dark wedges and bands up the walls and over the hood, the hams sharp-edged.

Giving the light the ring's size (`OmniLight3D.light_size` 0.84 m: soft shadows) crashed the editor build in
`climb_look.gd --perf=1` (every frame drawn from the first), deterministically, two runs of two:
`FATAL: Index p_index = 2048 is out of bounds (count = 2048)` in `LocalVector<unsigned int>::operator[]`. The crash
report's addresses, resolved with the linker's map of the same build: `_fellow_persistent_check()`, from
`_fill_instance_data()` in `_render_scene()`.

## Cause

Decision 0022's persistent instance data keeps one entry per surface in device memory and, for each map of its buffer
(a frame), a list of the entries written in it, so that each frame's region of the buffer catches up with the ones
written since it was last used. A list holds as many entries as the buffer (2048 here), on the assumption that a surface
is written at most once a frame. But an instance paired with a soft-shadowed light (an omni or spot light with a size)
marks itself dirty, and its surfaces are made anew — with new caches, each written once more in the same frame. In the
first frame the osteria is drawn every instance in the chandelier's reach is paired at once: more writes than entries.
(With only the saved frames drawn, the pairing happened in frames that wrote nothing.)

## Change

* `_fellow_persistent_check()`: past the list's end the count alone goes on (no write out of bounds).
* `_fellow_persistent_map()`: a region catching up from a map whose count exceeds its list takes every valid entry, as a
  region not seen before does. The current frame's region is written directly, as before.
* The showcase: the chandelier (its ring, rods, chain and candles) casts no shadow; its light stays a point.
  `--chandelier_size=<m>` gives it a size.

## Checks

* The osteria's perf runs on the RTX after the fix, the light sized (0.84 m): no crash (two runs, and two with the point); the frame's GPU
  time inside at night 9.63 and 10.81 ms against 8.54 and 8.62 with the point — the soft shadows cost 1-2 ms there.
* Inside at night (figure `docs/showcase/osteria_m290.jpg`: before, after, the light sized): without the chandelier's
  shadow the dark wedges up the right wall and the hood's flanks are gone, the hams' shadows stay hard; the GPU time
  8.50 ms (the point with the chandelier's shadow 8.54-8.62). The sized light also softens the hams' and the hood's
  shadows, and the glass bottles catch it as rows of bright specks. Thin dark arcs on the back and right walls stay in
  all three (not the chandelier's: not looked into).
* The regression suite on lavapipe, the editor and the release template: 49 of 49 exact, the template identical to the
  editor build.

## Decision

KEEP: the crash fixed (any scene whose instances are made again within a frame more than the buffer holds:
soft-shadowed lights, many instances entering a light's reach at once). The chandelier's artefacts gone by taking its
shadow away rather than by soft shadows: the same look where it mattered at no cost; the sized light stays a tool.

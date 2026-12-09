# 0515 — Plants pushed aside

Status: **KEEP** (a node; nothing changes without one) · Branch `fellow/geometry` · Code:
`modules/fellow_fluid/fellow_foliage_pusher_3d.{h,cpp}`, `servers/rendering/renderer_rd/effects/fellow_weather.{h,cpp}`
(`set_foliage_pushers()`, the block's tail), `scene_forward_clustered{,_inc}.glsl` (`fellow_push_top()`,
`fellow_wind_offset()`), `effects/fellow_strands.glsl` (`grass_push_top()`), `modules/fellow_editor` (gizmo, handle,
preset) · Check: `benchmarks/tools/lavapipe/foliage_push.gd`, the regression suite's `meadow`, Wind Lab
`--wind_pushers=<n>`, the kit's `P.grass()`

## Problem

FellowEngine's plants bend in the wind (decision 0125) and a terrain's grass near the camera is blades (0422-0423), but
nothing walking or rolling through them moved them: a character waded through a meadow as a ghost, its legs and a
boulder's lower half cut by blades standing straight through them. Characters now meet the world physically — steps,
pushing, being knocked (0311, 0312, 0509-0514) — and the vegetation near the camera was the area of the gap analysis
(m355) least worked on since milestone 293.

## Change

`FellowFoliagePusher3D` (module `fellow_fluid`): a sphere (`radius`, 0.4 m) that plants bend out of, and a trail
behind it (`trail`, 0.5 s) along which they stand up again; `strength` (1). Under a character about its knees (0.3 m
up), on a rolling body at its centre.

* **The scene side.** The pushers register themselves; once a frame (whichever is processed first) each one's sphere
  is taken — its centre, its radius (with the node's scale), where it was `trail` seconds ago (samples every 1/30 s,
  interpolated; a jump over 2 m starts the trail again) and its strength — and the nearest eight to the camera are
  handed to the renderer, with the previous frame's for the motion vectors, only when they differ from what it has (or
  while its previous frame's still differ: once more after they stop). A still pusher costs nothing after two frames;
  the editor is asked for a frame on each change (the plants standing up after a drag).
* **The renderer.** The weather's uniform block (bound to every Forward+ pass and to the strands) gains a tail after
  `FellowWeatherData` — so the passes that copy that struct do not copy it: the counts; the box all the pushers reach
  together, this frame's and the last; and three vec4 a pusher — its sphere, its trail's end and strength, and the
  circle its sphere and trail reach (worked out by the renderer). The block is bound while any pusher is
  (`is_active()`).
* **Plants of a `fellow_wind` material.** `fellow_wind_offset()` adds `fellow_push_top()` to the wind's bend at the
  plant's top: a plant outside the pushers' box is left at once, and one outside a pusher's circle skips it; for each
  sphere that reaches it, the point of its trail nearest the plant (its weight along the trail: 0 at its end, 1
  where it is), the sphere's widest across the plant's height, and the plant pushed out to that edge (radially; a
  plant's own direction from its place when the centre is on it), at most 0.75 of its height. The plant gives way as far
  as it bends in the wind — `smoothstep(0.1, 0.3, WIND_BEND)`: trees (0.05-0.1) not at all, bushes (0.3) and grass
  wholly. Wind and push together stay within the wind's own reach (0.76 of the height; MultiMesh culling's bound, so no
  margin changes); the bend's sheen counts the push. Without a wind, the push alone (no sway, no flutter).
* **A terrain's grass blades.** `grass_push_top()` does the same for each blade (its root, its height; wholly), in
  `strand_at()` before the lean, within the same reach.
* **Tools.** A gizmo (the sphere) and a radius handle, an icon, *Add Foliage Pusher* in the FellowEngine menu, a
  configuration warning off Forward+. Wind Lab `--wind_pushers=<n>`. The kit: `P.grass(parent, transforms)` (clumps of
  blades in the wind), and every `P.Character`, `P.Enemy` and `P.ball()` carries a pusher (radius their own + 0.1 m).

## Measurements

lavapipe, `foliage_push.gd` (a 9 m meadow of 3600 clumps of nine blades — a `fellow_wind` material, bend 1 — and/or a
flat FellowTerrain3D whose grass is blades within 15 m; a ball of 0.35 m rolling at 1.5 m/s for 2.4 s, its pusher
0.45 m, trail 0.5 s; 960×540):

* **Nothing changes without a pusher.** The meadow and the terrain's blades together in a 4 m/s wind, balls without
  pushers: the four pictures byte for byte milestone 357's build's.
* **Where the plants move** (the pixels changed against the same balls without pushers, seen from above): rolling, from
  0.74 m behind the ball's centre to 0.61 m before it — the trail 0.5 s × 1.5 m/s = 0.75 m; half a second after it
  stopped, only round it (−0.70 to +0.51 m about it, its shadow's side the longer). A still ball in a pusher of
  1.2 m: a ring of grass laid outwards, brightened by the sheen.
* **What the renderer is told.** 89 hand-overs in 110 frames: one a frame while rolling, then 17 after it stopped (15
  frames of trail settling, and two for the previous frame's) and none after.
* **What it looks like.** Blades and clumps no longer stand through the ball: they lean out of it, its foot clear on
  the ground; a row of eight still balls likewise (pictures sent with the milestone).
* **Pushers but no plants.** The same balls rolling over bare ground with and without pushers: the four pictures
  identical (the weather's block bound with the pushers changes nothing else).
* **Cost on lavapipe** (the frame's CPU time, median of 65 frames; lavapipe shades vertices on the CPU, so this is an
  upper bound for a GPU's share, not its measure): eight still balls in a row through the meadow's 777 600 vertices —
  first each vertex tested every sphere: 466-490 → 625-634 ms (+29-35 %); then with the pushers' box and each one's
  circle: 486-488 → 511-524 ms (+5-7 %), the picture byte for byte the same. The terrain's blades with eight: 567-569 →
  567-589 ms (0 to +4 %).
* **The regression suite.** 70 of the 71 pictures it had identical to their goldens, `gi_cover` within its declared
  tolerance (one level; identical in the `sdfgi_gather` group); the new scene `meadow` (wind plants, bushes, a tree, a
  wind, a standing and a rolling ball) blessed, the same in two runs. After the reach test, `meadow`, `materials`,
  `instances`, `terrain`, `hair`, `hair_strands` identical again.
* **The editor.** The editor check: no failures — the gizmo, the radius handle dragged 0.25 → 0.451 m and undone, the
  preset added with no warning, the icon; its 18 errors (a light function's texture, binding 65) are milestone 357's
  build's too. An idle editor with a pusher in the scene drew 1 frame in 10 s (an empty scene: 1).
* **The kit.** The toolkit's selftest 62 of 62; the square's 36 `play` steps (a pusher on the player, the passers-by and
  the boulders; the renderer told while they walk); the example's meadow (12 000 clumps) played on lavapipe.

## Decision

KEEP.

## Not done

* The cost on the RTX: Wind Lab `--wind_pushers=8` against 0.
* A trampled meadow that stays down (a texture the pushers write, recovering over minutes, as the snow's tracks): the
  trail here is seconds, at most eight pushers.
* Pushers for the Mobile renderer (it has no wind).
* The plants' own tilt (a plant aligned to a slope is pushed as if upright) and the push per vertex rather than per
  plant (the vertex shader has no stage for an instance: every vertex of a plant works out the same push).

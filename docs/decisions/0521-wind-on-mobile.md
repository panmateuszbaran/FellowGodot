# 0521 — The wind on the Mobile renderer

Status: **KEEP** (the same node-gated behaviour as Forward+'s) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/fellow_wind_inc.glsl` and `fellow_weather_data_inc.glsl` (new: Forward+'s code
moved there, shared), `forward_mobile/scene_forward_mobile{,_inc}.glsl`, `forward_mobile/scene_shader_forward_mobile.cpp`
(the render mode's define), `forward_mobile/render_forward_mobile.{h,cpp}` (bindings 26-28) · Check: `foliage_push.gd`
with `--rendering-method mobile`, the regression suite

## Problem

FellowEngine's plants bend and sway in a `FellowWind3D`, and since decisions 0515 and 0520 they are pushed aside and
trampled — on Forward+ only. The Mobile renderer, what Android builds and lighter machines use (and what the
prototyping kit's phone-shaped games would run on), compiled the materials' `WIND_*` values and drew the plants still.

## Change

* The plant's displacement (`fellow_wind_offset()` with the push and the trampling) moved from Forward+'s scene shader
  into `fellow_wind_inc.glsl`, and the weather's `FellowWeatherData` into `fellow_weather_data_inc.glsl`: the same text
  included where it was.
* Mobile: the render mode `fellow_wind` defines `FELLOW_WIND_USED`; its vertex shader includes the same functions and
  adds the displacement and the stem's tilt of the normal after the transform, as Forward+ does (local and world
  vertex coordinates). This frame's only: Mobile has no motion vectors; the sheen (a varying and the fragment's
  brightening) left out.
* Mobile's render pass set binds the weather's block (26; zeros without a weather), the gusts (27) and the trampled
  plants (28).
* `FellowFoliagePusher3D`'s warning now names only the Compatibility renderer.

## Measurements

lavapipe, `foliage_push.gd` with `--rendering-method mobile`:

* **Nothing changes without a wind or pushers**: the meadow's wind materials on Mobile, milestone 358's build against
  this one: both pictures identical.
* **The wind**: 38 % of the meadow's pixels move between 1.6 and 3.5 s in a 6 m/s wind.
* **A rolling ball with a 1 m pusher and trampling**, against the same wind without pushers: from 4.09 m behind its
  centre to 0.5 m before it while rolling, its whole path (−4.03 to 1.54 m) after it stopped; side by side with
  Forward+'s pictures, the same bend, ring and trail.
* Forward+ after the move: the regression suite's wind, weather and strand scenes (`meadow`, `materials`, `instances`,
  `terrain`, `hair_strands`, `lights`, `weathering`, `rain`, `snow`): all nine identical to their goldens.
* The regression suite has a new group, `mobile`: `meadow` rendered with the Mobile renderer (its golden blessed and
  looked at: the grass and the bushes bent in the meadow's wind, as on Forward+).

## Decision

KEEP.

Later (decision 0522): the shadows of back-face-culled wind materials (bushes, trees) were drawn with Mobile's shared
default shadow material and stood still; the render mode now counts as writing `VERTEX` (68 pixels of the meadow).

## Not done

* The sheen on Mobile (a varying more per vertex: phones' budget) — added by decision 0523.
* Mobile culls a MultiMesh by its whole box, not grown by the wind's reach (Forward+'s per-instance culling knows it):
  a meadow just outside the view may be culled while its edge's plants sway into it.
* The cost on a phone.

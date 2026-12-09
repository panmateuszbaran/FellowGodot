# FellowEngine — milestone 364 report (the wind on the Mobile renderer)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0521 (node-gated, as on Forward+). The cloud
container; no GPU.

## What

FellowEngine's plants sway in a `FellowWind3D`, part round a `FellowFoliagePusher3D` and lie down where one trampled —
until now on Forward+ only. The Mobile renderer (Android builds, lighter machines, the prototyping kit's phone-shaped
games) compiled the materials' `WIND_*` values and drew the plants still.

Forward+'s displacement moved, unchanged, into two shared includes (`fellow_wind_inc.glsl`: the gusts, the push, the
trampling; `fellow_weather_data_inc.glsl`: the weather's block). Mobile's vertex shader includes them for the materials
with the `fellow_wind` render mode and adds the displacement and the stem's tilt of the normal after the transform, as
Forward+ does; its render pass set binds the weather's block (26), the gusts (27) and the trampled plants (28). This
frame's displacement only: Mobile has no motion vectors, and the sheen is left out (a varying more per vertex).

## Measured (lavapipe, `foliage_push.gd --rendering-method mobile`)

| check | result |
|---|---|
| no wind, no pushers: milestone 358's build against this one | identical |
| a 6 m/s wind, 1.6 s against 3.5 s | 38 % of the meadow's pixels move |
| a rolling ball, a 1 m pusher, trampling | the ring from 4.09 m behind it to 0.5 m ahead while rolling; its whole path (−4.03 to 1.54 m) lying down after it stopped; side by side with Forward+'s pictures the same bend, ring and trail |

A soak of milestone 363's trampling (eight balls going round the meadow for three minutes of game time at 30 fps,
14 472 stamps): no error, objects, resources and video memory flat.

## Checks

* Forward+ after the move: the regression suite's `meadow`, `materials`, `instances`, `terrain`, `hair_strands`,
  `lights`, `weathering`, `rain`, `snow` identical to their goldens.
* A new regression group, `mobile`: `meadow` on the Mobile renderer, its golden blessed (looked at: the grass and the
  bushes bent in the wind).
* The class reference (`xmllint`, `make_rst.py --dry-run`), `clang-format`.

## Next

The cost on a phone and on the RTX (Wind Lab with pushers), the sheen on Mobile, the MultiMesh's culling grown by the
wind's reach on Mobile.

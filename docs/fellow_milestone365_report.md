# FellowEngine — milestone 365 report (the wind on the Compatibility renderer)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0522 (node-gated, as on the other renderers), with a
fix to decision 0521. The cloud container; no GPU.

## What

The Compatibility renderer — the web's only renderer, and OpenGL 3.3 machines' — drew FellowEngine's wind plants
still. It has no `RendererRD::FellowWeather`, which holds the wind for the other two, so a small renderer-agnostic
store, `FellowCompatibilityWind`, takes the wind's and the pushers' state from `FellowWind3D` and
`FellowFoliagePusher3D` when that is missing, and the GLES3 scene renderer binds it as a uniform block (15) with the
gusts' texture (unit −12). The vertex shader includes the same `fellow_wind_inc.glsl` as Forward+ and Mobile (its two
texture reads became macros), and adds the displacement and the tilt of the normal after the transform; while no wind
blows and no pusher pushes, it skips the computation (weak GPUs). Trampling stays on the RenderingDevice renderers (its
kernel is compute).

On the way: a bush in Compatibility's meadow looked like a bowl. Mobile and Compatibility draw the shadows of a
back-face-culled material that does not write `VERTEX` with a shared default material — and a wind material was one,
so its shadows stood still and a pushed bush was darkened by the shadow of where it stood. The render mode now counts
as writing `VERTEX` on both (Forward+ already did).

## Measured (llvmpipe, Mesa's OpenGL on the CPU)

| check | result |
|---|---|
| a 6 m/s wind, 1.6 s against 3.5 s | 37 % of the meadow's pixels move (3.7 % before; Mobile 38 %) |
| a rolling ball with a pusher | the plants part round it and stand up behind it, over the same pixels as Forward+'s |
| trampling on | the pusher's picture, no error |
| no wind, no pushers, scenes without wind materials | identical to milestone 364's build |
| the meadow (wind materials), no wind | 219 and 179 of 129 600 pixels differ, nearly all by one level: the GL compiler's rounding of the unchanged code (four ways tried; Mobile's SPIR-V was exact) |

## Checks

* The regression suite: Forward+'s nine wind, weather and strand scenes identical after the include's macros; a new
  group `compatibility` (the meadow, blessed and looked at); `mobile/meadow` re-blessed for the shadows' fix (68
  pixels).
* `clang-format`; the class reference (`xmllint`, `make_rst.py --dry-run`).

## Next

The sheen on Mobile and Compatibility; trampling on Compatibility without compute.

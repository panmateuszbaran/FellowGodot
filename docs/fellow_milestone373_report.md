# FellowEngine — milestone 373 report (the weather on surfaces on the Mobile renderer)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0530. The cloud container; no GPU.

## What

Until now only Forward+ showed rain, snow and weathering on surfaces. The Mobile renderer drew the falling drops and
flakes but left the scene dry and bare:
* wet surfaces, puddles with ripples, and the ground dry under shelter;
* frost, and snow cover with its tracks;
* `FellowWeathering3D`'s streaks and damp.

Mobile renders the textures these effects read just as Forward+ does: the rain's heightfield, the ripples, the snow's
tracks and the weathering's layers. Only the scene shader's part was missing.

* **One copy of the code.** Forward+'s code moved unchanged into a shared include,
  `fellow_weather_surface_inc.glsl`, as the wind's did in milestone 364.
* **Mobile's colour pass.** Mobile includes the file and binds the four textures. It calls the code after the material
  and its decals, in full precision.
* **A specialization.** Only the opaque pass's pipelines carry the code, under Forward+'s conditions. The flag is
  stock's free bit 19 of Mobile's specialization constants.
* **Differences from Forward+.** Transparent materials stay dry, as on Forward+. Mobile has no depth pre-pass and no
  screen-space reflections, so its puddles reflect the sky and the reflection probes.
* **Warnings.** The warnings now name Compatibility alone. FellowWeathering3D gets the warning it lacked.

## Checks

* **Mobile before and after, against Forward+.** The suite's `rain`, `snow` and `weathering` scenes were drawn on
  lavapipe in full precision with a build without the change and one with it. Mean absolute difference from
  Forward+'s goldens:

  | scene | before | after |
  |---|---|---|
  | rain | 29.8 | 4.8 (the rest is the rainbow, in the sky) |
  | snow | 18.9 | 0.21 |
  | weathering | 2.4 | 0.92 |

  The pictures were looked at: a wet street with a dry patch under the shelter, the snow cover, and streaks and damp on
  the house.
* **The suite passes**: 80 scenes in 27.7 min.
  * Forward+ is exact, with `gi_cover` within its known one-level flake. Moving the code changed nothing there.
  * Mobile's five earlier goldens are exact, so nothing changes without the weather nodes.
  * `mobile/rain`, `mobile/snow` and `mobile/weathering` are new goldens; the `mobile` group now passes with 8 scenes.
* **Half precision on lavapipe.** The rain and weathering scenes lose the sun, as 19 of 43 scenes already did (decision
  0526), but the wetting shows. The snow scene's black specks were there before the change.
* **The class reference validates.** No warnings.

## Next

Compatibility. It renders particle heightfields, but the weather's block, the ripples and the snow's tracks come from
`FellowWeather` and compute kernels, which it does not have. A port would follow the trampling's (milestone 368):
* a store for the weather's data;
* the kernels as fragment passes;
* the include's texture reads and scene matrices behind macros.

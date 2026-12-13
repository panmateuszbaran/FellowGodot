# 0572 — the Compatibility renderer's spot shadow bias as Forward+'s

Status: **KEEP** (`shadows/compatibility_spot_bias`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`: the spot light's shadow pass drawn without a bias, its bias in the
  shadow data's padding;
* `drivers/gles3/shaders/scene.glsl`: the bias added to the receiver's depth (`FELLOW_SPOT_SHADOW_BIAS`);
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_spot_bias` group, `shadowed_street`.

## Problem

Milestone 414's light grid gave every shadowed light a pass on every object its range reaches. In FellowBench's Lights
Lab that showed one metal column lit in horizontal bands, on the RTX and on llvmpipe alike, where Forward+ draws it
clean. Milestone 414 found that stock Compatibility draws the same bands when its limits let it pair the light with the
column.

Narrowed down in the suite's project:
* The bands come from one light: a spot light 11 m from the column, lighting its face nearly head-on (N·L about
  0.96). With only that light in the scene they stay.
* With the light's `shadow_bias` raised from 0.03 (the default) to 0.2 they go; with `shadow_normal_bias` tripled they
  thin but stay. They are self-shadowing for want of depth bias.

The two renderers apply a spot light's bias differently:
* **Forward+ and Mobile** draw the map without a bias and add `shadow_bias / 100` to the receiver's depth in the map's
  space where they read it (before the perspective divide). In world terms the offset grows with the distance from the
  light, as the map's depth precision and texels do.
* **Compatibility** pushes each caster's vertex away from the light while drawing the map, by
  `shadow_bias × range / 10 / distance` (`vertex += vertex × bias / |vertex|²`). The offset shrinks with distance: 6 mm
  at 11 m for the default bias and a 20 m range.

The normal bias is the same formula in both (per vertex on Compatibility, per pixel on Forward+).

## Change

`rendering/fellow/shadows/compatibility_spot_bias` (off, start-up). With it, Forward+'s scheme on Compatibility:
* a spot light's shadow pass is drawn with no bias;
* its `shadow_bias / 100` goes into the positional shadow data's padding;
* the scene shader adds it to the shadow coordinate's depth, in the vertex stage with the rest of the coordinate (a
  global define, `FELLOW_SPOT_SHADOW_BIAS`: without the option the shader is stock's).

Omni lights are left as they are: both renderers subtract `shadow_bias`, in metres, from the distance they compare.

## Measurements

Compatibility with every option (`compatibility_all`'s) against Forward+'s golden, lavapipe:

| scene | stock's bias | **Forward+'s** |
|---|---:|---:|
| `shadowed_street` (new: the Lab with its 22 shadowed lights only) | 1.317 (578 pixels over 16) | **0.810** (4) |
| `spot_shadows` (thin casters, a ball) | 5.018 (13 144) | **4.637** (11 919) |
| `ies_lights` | 0.340 (33) | 0.330 (32) |
| `lights`, `soft_lights` | 1.857, 2.026 | the same (9 levels at most in a few pixels) |

* `shadowed_street`: the column's bands gone.
* `spot_shadows`: the rings on the ball gone. Its fence's and lattice's shadows stay attached to them, as on Forward+.

No GPU here: the cost is an add in the vertex stage of a spot light's pass.

The suite: 198 scenes (7 new: `shadowed_street` in `base` and `compatibility_all`, the group `compatibility_spot_bias`),
196 identical to their goldens and `gi_cover` 1 level off in 0.08-0.1 % of its pixels in `base` and `sdfgi_gather`
(SDFGI's known variation, also between the template and the editor build in `sdfgi_gather`); the release template's
other pictures identical to the editor build's; no errors; 83 minutes.

## Decision

KEEP, off by default as the other Compatibility options.

Rejected: a larger default `shadow_bias` for spot lights on Compatibility. It would keep stock's shrinking offset, too
small far from the light and too large near it, and differ from the value set in the editor.

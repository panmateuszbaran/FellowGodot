# 0580 — soft shadows from a light's size on the Compatibility renderer

Status: **KEEP** (`shadows/compatibility_soft_shadows`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`: the defines, each shadow's size and blur, the maps' depth sampler;
* `drivers/gles3/shaders/scene.glsl`: the blocker search and the filter;
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_soft_shadows` group.

## Problem

Forward+ and Mobile give an omni or spot light with a size (`light_size`, with `shadow_blur` above 0) soft shadows:
* a blocker search over a disk in the light's map;
* the penumbra from the blockers' depth;
* a filter over a disk as wide as the penumbra (PCSS).

The shadow is sharp where the caster touches the receiver and soft further away. The Compatibility renderer ignores the
size. It filters a spot light's shadow with a fixed kernel (5 or 13 taps) and an omni light's not at all (one
comparison in its cube map). The suite's `soft_lights` (an omni light, a cube-mapped omni light and a spot light with
sizes 0.3-0.6 m) was 2.17 levels from Forward+ with every Compatibility option. Its shadows were hard-edged where
Forward+'s fade out.

## Change

`rendering/fellow/shadows/compatibility_soft_shadows` (off, read at start-up). A spot or omni light with a size and a
blur, in its own pass, samples its shadow as the other renderers do (`scene_forward_lights_inc.glsl`):
* **The blocker search.** A Vogel disk of the positional soft shadow quality's sample count, rotated per pixel by the
  same hash. Hard quality turns the option off. A spot light's disk lies in its map's coordinates: the light's size
  over its range, over the cone's half-angle tangent, times its depth along the axis. An omni light's disk lies in its
  space, in metres, round the direction to the pixel.
* **The depths.** The light's map is read as depths through a sampler object without the comparison, on FellowEngine's
  fifteenth unit from the top. Stock's comparison sampler stays on the light's unit.
* **The filter.** The same disk as wide as the penumbra, through the comparison sampler, averaged.
* **The receiver plane** (Forward+'s decision 0457, `shadows/positional_receiver_plane`). Each tap is also compared
  with the receiver's own plane, from the pixel's position derivatives. Where no tap is nearer the light than both, the
  blockers found were the receiver itself, and the pixel is lit.

Each light's size and blur go into its shadow data's padding. An omni light's bias also goes there, as the receiver
plane's margin. Stock's bias stays where it applies it, in the map.

Not done:
* directional lights' angular distance;
* the soft filter of lights without a size (Forward+'s `soft_shadow_samples` PCF), which keep stock's kernel.

## Measurements

`soft_lights` with every other Compatibility option, against Forward+'s golden (lavapipe):

| | stock's shadows | **soft** |
|---|---:|---:|
| levels from Forward+ | 2.17 | **1.41** |
| pixels more than 16 levels off | 3 870 | **1 047** |

Most of the rest:
* the per-pixel rotation's noise, which differs between the renderers (Forward+ also turns it with its frame count);
* the sun's shadow, whose angular distance stays hard here.

Scenes whose lights have no size are unchanged with the option (`lights`, `shadowed_street`: identical pictures). With
a web browser's 16 texture units (`debug/gl_texture_units`) `soft_lights` draws the same, without errors.

No GPU here: the cost is twice the sample count's taps (8 + 8 at Soft Low) in a soft light's pass where its blockers are
found, and 8 where they are not.

The suite: 235 of 236 scenes (3 new: the `compatibility_soft_shadows` group) identical to their goldens and `gi_cover` 1
level off in 0.08 % of its pixels (SDFGI's known variation; the release template's 1 level off in 2.4 %); every other
picture unchanged; the release template's other pictures identical to the editor build's; no errors; 80 minutes.

## Decision

KEEP, off as the other Compatibility options.

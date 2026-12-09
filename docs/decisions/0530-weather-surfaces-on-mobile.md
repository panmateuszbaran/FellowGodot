# 0530 — the weather on surfaces on the Mobile renderer

Status: **KEEP** · Branch `fellow/geometry` · Code: `servers/rendering/renderer_rd/shaders/fellow_weather_surface_inc.glsl`
(new, Forward+'s code moved), `forward_mobile/scene_forward_mobile{,_inc}.glsl`,
`forward_mobile/render_forward_mobile.cpp`, `forward_mobile/scene_shader_forward_mobile.h`; the warnings of
`FellowRain3D`, `FellowSnowTracker3D`, `FellowWeathering3D` · Check: the regression suite (`mobile/rain`,
`mobile/snow`, `mobile/weathering` new)

## Problem

`FellowRain3D` and `FellowWeathering3D` change what opaque materials look like in Forward+'s scene shader:
* the rain wets surfaces, fills puddles and ripples them, and leaves the ground dry under shelter (decisions 0124,
  0138, 0139);
* frost (decision 0136) and snow with its tracks (decisions 0128, 0130) cover what faces up;
* the weathering adds streaks and damp (decision 0332).

The Mobile renderer drew none of this. Rain on Mobile was drops over a dry street, snow was flakes over a bare plane, and
the node's warning said so (decision 0526's sweep: "no wet surfaces"). Mobile is a RenderingDevice renderer like
Forward+, and the textures these effects read are made the same way on both:
* the rain's heightfield is a particles collision heightfield, which Mobile also renders;
* the ripples and the snow's tracks come from compute kernels;
* the weathering's layers are heightfields.

Only the shader and its bindings were missing.

## Change

* **One copy of the code.** Forward+'s functions — `fellow_wet_surface`, `fellow_frost`, `fellow_snow_cover`, the
  weathering's `fellow_wx_*` and `fellow_weathering_apply`, and `fellow_wetness_apply` — move unchanged into
  `fellow_weather_surface_inc.glsl`, as the wind's moved in decision 0521. Forward+ includes it where the functions
  were.
* **Mobile's bindings.** Mobile includes the file in its fragment stage and binds the four textures in its render pass
  set (bindings 29-32; Forward+'s 50, 51, 53, 55). As on Forward+, the heightfield and the layers are bound only in the
  camera's passes, never in the passes that draw into them.
* **Mobile's call.** Mobile calls the functions after the material's code and its decals, as Forward+ does: weathering,
  then wetting, frost and snow. They run in full precision, and the results go back into Mobile's half-precision
  albedo, roughness, metallic and normal.
* **A specialization bit.** Only the opaque colour pass's pipelines carry the code. The bit is stock's free bit 19 of
  Mobile's first constant word (`fellow_wetness`). It is set under Forward+'s conditions:
  * rain, snow or frost on;
  * weathering on;
  * with stable scene bits (decision 0161), as soon as a node that can wet the scene exists.

  Transparent materials stay dry, as on Forward+. Mobile has no depth pre-pass, so there is no pre-pass wetting, and
  no screen-space reflections: its puddles reflect the sky and the reflection probes.
* **Warnings.** The rain's and the snow tracker's warnings now apply to Compatibility only. FellowWeathering3D gets one
  for Compatibility, which it lacked.

## Measurements

The cloud container, lavapipe, 512x288, Mobile in full precision (`debug/mobile_full_precision`, decision 0524). The
suite's `rain`, `snow` and `weathering` scenes were drawn on Mobile before and after the change and compared with
Forward+'s goldens (mean absolute difference in levels of 255, and the share of pixels more than 16 levels off):

| scene | Mobile before | Mobile after | pixels changed by the change |
|---|---|---|---|
| rain | 29.8 (64.2 %) | 4.8 (5.3 %, all in the sky: the rainbow and drops) | 92 884 of 147 456 |
| snow | 18.9 (64.3 %) | 0.21 (0.0 %) | 94 771 |
| weathering | 2.4 (2.4 %) | 0.92 (0.0 %) | 28 355 |

What the pictures show:
* the wet street is dark and glossy with a dry patch under the shelter;
* the snow covers the plane;
* streaks hang under the sills and the damp rises at the walls' foot, as on Forward+.

There were no engine errors. Without these nodes Mobile's frame does not change: the suite's earlier Mobile goldens
(`meadow`, `lights`, `materials`, `water`, `light_function`) are exact. The whole suite passes (80 scenes, 27.7 min on
the cloud's two CPUs): Forward+'s scenes are exact (`gi_cover` within its known one-level flake), so moving the code
into the include changed nothing there. The three Mobile pictures are the `mobile` group's new goldens.

In half precision on lavapipe the rain's and the weathering's scenes lose the sun, as 19 of the 43 scenes did before
(decision 0526). The wetting itself shows: the street is wet and the walls are streaked. The snow scene's black specks
in the sky, the flakes in half precision, were there before the change (28 pixels both times).

## Decision

KEEP. Compatibility is next. It renders particle heightfields, but the weather's block, the ripples and the snow's
tracks come from `FellowWeather` and compute kernels, which it does not have.

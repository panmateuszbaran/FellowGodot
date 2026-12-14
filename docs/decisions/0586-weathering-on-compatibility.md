# 0586 — FellowWeathering3D on the Compatibility renderer

Status: **KEEP** (the node, as on the other renderers) · Branch `fellow/geometry` · Code:
* `modules/fellow_fluid/fellow_weathering_3d.cpp`: the state handed to the Compatibility renderer; its warning;
* `servers/rendering/fellow_compatibility_wind.{h,cpp}`: the state, the block's weathering;
* `drivers/gles3/storage/particles_storage.{h,cpp}`: a heightfield drawn into a layer of another texture;
* `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`: the layers' array, its binding, the specialization;
* `drivers/gles3/shaders/scene.glsl`, `fellow_weather_block_inc.glsl`: the shared weathering code, compiled here;
* `servers/rendering/renderer_rd/shaders/fellow_weather_surface_inc.glsl`: the layers' read as a macro.

Check: the regression suite's `compatibility_weathering` group, and `weathering` in the `compatibility` group.

## Problem

`FellowWeathering3D` (decision 0332) weathers every opaque surface of the instances in its cull mask, from the scene's
shape:
* a patina;
* streaks hanging from the ledges above;
* damp at the walls' foot.

It finds the ledges and the ground in a stack of particle collision heightfields around the camera, drawn into the
layers of one depth texture array. Forward+ and Mobile (milestone 373) read it in their scene shaders. The
Compatibility renderer drew nothing: the node told the editor so, and the suite's `weathering` was 2.34 levels from
Forward+ with every Compatibility option, its house clean.

Everything else was already there:
* Milestone 391 (decision 0548) brought the weather on surfaces to Compatibility through the same shared shader code,
  with the weathering left out (`FELLOW_WX_NO_WEATHERING`).
* This renderer draws particle collision heightfields (the rain's shelter).

## Change

No option: the node weathers where it is, as on the other renderers. Without one nothing changes.

* **The state.** Without a RenderingDevice, `FellowWeathering3D` gives its state to `FellowCompatibilityWind`, as
  `FellowRain3D` gives the weather on surfaces. The block gets RendererRD::FellowWeather's weathering vectors after the
  weather's: strengths, colours, the layers' size, base, height and centres. They are filled the same way.
* **The layers.** At the scene's start the renderer keeps a depth array (32-bit float), `heightfield_resolution`
  texels square, a layer per heightfield. Each of the node's heightfields is targeted at its layer:
  * `ParticlesStorage` draws a targeted heightfield through a framebuffer of that layer, in place of its own texture;
  * a heightfield targeted anew is drawn again (from the next frame).

  The array is freed when the weathering stops.
* **The shader.** A specialization, `FELLOW_WEATHERING`, on top of the weather's `FELLOW_WETNESS`. It is given in
  the opaque colour passes of lit materials while the weathering is on, where the draw leaves one more texture unit.
  * The layers are read on FellowEngine's sixteenth unit from the top, through the heightfield's nearest sampler object
    (a depth texture is not filtered on OpenGL ES).
  * The shared `fellow_weathering_apply()` runs before the wetting, for the instances in the cull mask, as on
    Forward+. It runs in every colour pass (each light's pass draws the same surface).
  * The shared code reads its layers through a macro, `FELLOW_WX_LAYERS`. The RenderingDevice renderers' expands to
    their read as before.

The configuration warning for Compatibility is gone.

## Measurements

Against Forward+'s golden (lavapipe):

| `weathering` | before | **after** |
|---|---:|---:|
| every Compatibility option | 2.34 | **0.74** |

The streaks under the sills, cornice and balcony and the damp at the foot are drawn where Forward+ draws them. The rest
is the scene's shading (1-3 levels on the ground). Stock Compatibility now weathers the house too (the `compatibility`
group's new golden). The other scenes are unchanged, the rain's and snow's included.

No GPU here, so the cost is counted, not measured:
* the layers: 4 bytes a texel, 64 MB at the node's defaults (16 layers of 1024²), as on the other renderers;
* each heightfield drawn when it moves;
* in a weathered surface's fragments, Forward+'s code: two noises for the patina, up to a few layer reads for the
  streaks and damp.

The suite: 271 of 272 scenes (2 new: `weathering` in the `compatibility` group and the `compatibility_weathering` group)
identical to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other
picture unchanged; the release template's pictures identical to the editor build's (`gi_cover` the same 1 level in 0.07
%); no errors; 82 minutes.

## Decision

KEEP.

# 0535 — the sky atmosphere, the volumetric clouds and their shadows on the Mobile renderer

Status: **KEEP** · Branch `fellow/geometry` · Code: `renderer_scene_render_rd.{h,cpp}` (the atmosphere's update, the
clouds' pass and their shadow's, moved from Forward+), `effects/fellow_atmosphere.{h,cpp}` and `effects/fellow_clouds.{h,cpp}` (a raster
mode each), `effects/fellow_raster_blend.h` (new), `shaders/effects/fellow_atmosphere_{params,apply}_inc.glsl`,
`fellow_atmosphere_raster.glsl`, `fellow_clouds_{params,composite}_inc.glsl`, `fellow_clouds_raster.glsl` (new),
`forward_mobile/render_forward_mobile.{h,cpp}`, `forward_mobile/scene_forward_mobile{,_inc}.glsl` and
`scene_shader_forward_mobile.h` (the clouds' shadow and sky cover) · Check: the regression suite (`mobile_post/sky` new)

## Problem

With `post/atmosphere/enabled` and `post/clouds/enabled` on, the suite's sky scene on Forward+ shows:
* cumulus over a blue sky;
* the sun's light warmed by the atmosphere;
* haze towards the horizon.

The Mobile renderer drew none of it: the plain procedural sky, a white sun, no haze. It differed from Forward+'s
golden by a mean of 19.9 levels, and 85 218 of 147 456 pixels were more than 16 levels off.

The causes were two. Forward+ alone updated the atmosphere's tables and the sun's tint, and called the clouds' pass.
And the aerial perspective and the clouds' composite write the colour buffer from compute passes, which Mobile's
colour buffer, an attachment, does not allow (the same obstacle as decisions 0532 and 0533).

## Change

* **Shared passes.** Forward+'s `_fellow_update_atmosphere()` and `_fellow_process_clouds()` move unchanged into
  RendererSceneRenderRD, with their members. They now take the camera's projection: Forward+ passes its jittered one,
  Mobile its own. `_fellow_free_sky_effects()` frees what they made, for both renderers' destructors.
* **Shared arithmetic.** The aerial perspective and the clouds' composite move into includes:
  * `fellow_aerial_at()`, which gives the air's light and transmittance;
  * `fellow_clouds_over()`, which gives the clouds' light and transmittance, and a lightning flash's glow.

  Forward+'s compute passes call them in the same order of operations as before. Their parameter blocks move into
  includes as well.
* **Raster entries.** `fellow_atmosphere_raster.glsl` and `fellow_clouds_raster.glsl` draw a full-screen triangle that
  returns (light, transmittance). The blend gives colour × transmittance + light, the light divided by Mobile's luminance
  multiplier.
* **One helper for these draws.** `FellowRasterBlend` keeps one pipeline per framebuffer format and draws the triangle.
  It serves the atmosphere and the clouds. The gas's and the rainbow's draws (decisions 0532, 0533) keep their own code.
* **Mobile's frame.** Mobile updates the atmosphere before setting up its sky, as Forward+ does: the tables for a sky
  shader, the camera's height, and the sun's tint (applied by the light storage from the next frame, as on Forward+).
  When the aerial perspective or the clouds are on, it does not merge its transparent pass into the opaque one. Between
  the two passes it draws the aerial perspective, then the clouds over a sky background, then the rainbow and the gas,
  in Forward+'s order.
* **Shader baker.** Mobile's override makes both effects and their raster versions.
* **The clouds' shadows.** `_fellow_process_cloud_shadow()` moves into the shared renderer too. It draws the clouds'
  shadow map, fills the weather block's fields for it, sets how overcast the sky is for its shader, and runs the
  showers' probe. Mobile calls it before writing the weather block (milestone 367), as Forward+ calls it before its
  colour passes. Mobile's scene shader then does what Forward+'s does:
  * the sun's shadow is multiplied by the clouds' map (the point moved down along the sun to the ground, the clear
    sky's share towards the map's edges);
  * the sky's ambient light and its reflections are greyed where the clouds cover it.

  This runs under a specialization bit (stock's free bit 31 of Mobile's second constant word) with the map at binding
  33, white while there is none. With stable scene bits the bit stays on once it has been on (decision 0161).

Still Forward+'s alone: the bloom, light shafts and local exposure. The shared post process runs them only where the
colour buffer can be a storage image, although they only read it (next).

## Measurements

The cloud container, lavapipe, 512x288, Mobile in full precision, the suite's sky scene with the post group's
settings, against Forward+'s golden:

| | mean difference (levels) | pixels more than 16 levels off | sky's mean | ground's mean |
|---|---|---|---|---|
| Mobile before | 19.89 | 85 218 | 17.24 | 23.83 |
| Mobile, atmosphere and clouds | 7.68 | 24 729 | 7.91 | 7.27 |
| Mobile, their shadows too | 6.60 | 20 019 | 7.50 | 5.07 |

* **After:** the same clouds, the same warm light on the tower, the same haze at the horizon. The clouds' shadow now
  falls on the tower's side and darkens the distant ground. What is left is mostly Forward+'s bloom, light shafts and
  local exposure.
* **Forward+:** its post golden is exact. Moving the passes and the arithmetic changed nothing.
* **The whole suite passes** (85 scenes, 22.6 min): Forward+'s goldens and Mobile's earlier ones are exact.
  `mobile_post/sky` (the Mobile renderer with the post group's settings) is a new group and golden.

## Decision

KEEP. A frame with these effects on Mobile loses the merged subpasses, as with the gas (decision 0532), and the
clouds' trace costs what it costs on Forward+. Whether a phone can afford them is to be measured. They are a project's
choice: the settings are off by default.

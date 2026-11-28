# 0398 — The clouds as domes, without streaks; moonlit at night

Status: **KEEP**, on wherever the clouds' realism is on (`post/clouds/enabled`, off by default; `post/clouds/detail`
and `post/clouds/realism`, on) · Branch `fellow/geometry` · Settings: `rendering/fellow/post/clouds/domes` (on),
`rendering/fellow/post/clouds/light_color` (white) · Code: `shaders/effects/fellow_clouds.glsl` (`weather_field()`,
`cloud_density_lod()`, `integrate_sample_real()`, the trace's light), `effects/fellow_clouds.{h,cpp}`,
`forward_clustered/render_forward_clustered.cpp`, `fellow_settings{.cpp,_look.h}`; the showcase:
`showcase/scripts/rooftops_night.gd` (`moon_cloud_light`, `MOON_CLOUDS`); `showcase/tools/sky_look.gd` (`--night=1`)

## Problem

The owner, after milestone 256: "the clouds look poor at our place". On the RTX at 1080p the square's sky
(`docs/showcase/clouds_m257.jpg`, before):

* **Boxes and towers.** A cloud's top over a ground point rose with the weather field's local coverage from 0.3 of the
  layer at its footprint's rim (`top = 0.3 + 0.7 × coverage`): every footprint stood up as a wall 0.66 km high (the
  showcase's layer is 2.2 km), flat-topped where the coverage saturated — clouds like boxes, and over narrow footprints
  like towers, thin columns of cloud.
* **Vertical streaks.** The weather field's two finer octaves (decision 0324: rough outlines at more scales) were
  sampled in two dimensions, the same at every height: on those walls they fluted the clouds' sides with vertical
  stripes, as if drawn with a comb.
* **Flat noise, no billows.** The shape noise was thresholded as a product with the height profile; its narrow spread
  (0.55-1) moved the cloud's surface by a few per cent of its height: smooth flat tops, the detail octaves alone making
  a speckle over them.
* **Smoke at night.** Under the moon the clouds were dark neutral grey shapes over a navy sky — ash or smoke. The
  showcase dims its sky's sun to a tenth of the moon so that the stars show (milestone 216), and the clouds take their
  light from that sun: by day they get three times the scene's sun, at night a fifth of the scene's moon (fifteen
  times less), and white.

## Change

* **Domes** (`post/clouds/domes`, with the realism). A cloud's top over a ground point rises from its footprint's rim
  as a dome's, `sqrt(x (2 − x))` over the footprint's depth x (the weather field over its threshold, over 0.8 of the
  coverage: the tallest only where the field peaks), its base flat and broad. The shape noise is thresholded by the
  height profile times the coverage (Schneider's form, `remap(base, 1 − profile × coverage, 1, 0, 1)`): where a dome
  thins — at its top, at its rim — only the noise's crests stay, bulges of a few hundred metres: cumulus.
* **No streaks.** The weather field's finer octaves sampled in three dimensions (they vary with height).
* **Billows, not foam.** On the domes' surfaces, mostly thin cloud, decision 0324's cauliflower and turbulence octaves
  had covered them in a white foam at 1080p: their weights 0.5 → 0.35 and 0.3 → 0.12, and the light march's samples do
  not see the turbulence (light diffuses over tens of metres in a cloud: its finest bumps do not shade one another).
* **The clouds' light** (`post/clouds/light_color`, white): the light the clouds scatter, the sun's and the sky's on
  them, multiplied by a colour (above 1 allowed), the air in front of them as it was. The showcase's night sets it,
  as the moon rises, to `MOON_CLOUDS` (0.45, 0.58, 1) × 5: its sky's sun stays white and dim for the stars, its clouds
  moonlit, bluish, silver at the edges towards the moon.

## Checks

* The RTX at 1080p (`sky_look.gd` over the showcase's plain, and the square by day and at night with `climb_look.gd`):
  cumulus with flat grey bases, domed tops of bulges, no vertical streaks, no boxes; at night bluish moonlit clouds
  over the navy sky (the sky 24-25, 34, 48 as before; a cloud over the square 45, 45, 47 → 66, 70, 81) —
  `docs/showcase/clouds_m257.jpg`.
* Steps on the way (RTX): the domes with the product's threshold — flat tops, still streaked; the noise thresholded
  Schneider's way — bulges, but a foam of turbulence over them at 1080p (lavapipe's 640 × 360 does not show it: the
  finer octaves reach three times farther at 1080p); the moon's colour on the sky's sun itself — the clouds right, but
  the night sky a saturated royal blue (13, 38, 69): the colour moved to the clouds alone.
* The image regression suite: 47 of 48 scenes exact; the sky scene (`post/sky`, the clouds on) blessed with the domes.
* The cost (RTX, the square by day under its clouds, 14 s, off and on alternating, two runs each): the clouds' pass
  0.906-0.914 → 1.005-1.087 ms (a dome's surface is more cloud to march finely than a wall's top); the frame's GPU
  time 9.69-9.79 → 9.73-9.90 ms.

## Decision

KEEP on (with the realism): the clouds' shapes and light are a look the owner judges; `post/clouds/domes` off gives
milestone 182's shapes back.

## Rejected

* **The moon's colour on the sky's sun** (the showcase): bluish clouds, but the sky through the atmosphere's tables
  as blue as its saturation (1.6) makes it — a night sky the owner had not asked to change.
* **Lighter fine octaves without the domes**: the walls and their streaks were the shapes', not the detail's.

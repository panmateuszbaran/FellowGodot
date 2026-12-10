# 0538 — the smoke's shadow on the scene on the Mobile renderer

Status: **KEEP** · Branch `fellow/geometry` · Code: `effects/fellow_gas.{h,cpp}` (`process_sun_map()`, a render mode),
`shaders/effects/fellow_gas_render.glsl` (`MODE_SUN_MAP`), `effects/fellow_weather.{h,cpp}` (the map in the weather's
block), `forward_mobile/render_forward_mobile.{h,cpp}` (the gas's frame begun before the opaque pass; binding 34),
`forward_mobile/scene_forward_mobile{,_inc}.glsl` (the first directional light through the map) · Check: the regression
suite (`mobile/fire` re-blessed)

## Problem

On Forward+ a gas volume's smoke shades the sun on the surfaces under it. Its renderer marches each pixel of the depth
pre-pass towards the sun through the volumes' light textures (the smoke's optical depth towards the sun, decision 0118)
and multiplies the contact shadow mask the opaque pass reads.

The Mobile renderer drew the volumes from milestone 375 (decision 0532), but not this shadow: it has no depth pre-pass
and no such mask. In the suite's fire scene the plume's shadow on the ground was missing, 428 pixels more than 16 levels
off Forward+'s golden.

## Change

* **A sun map** (`FellowGas::process_sun_map()`, the compute mode `MODE_SUN_MAP`). It looks at the frame's volumes that
  cast shadows from the sun:
  * a plane facing the sun above them, covering them with a texel's margin, 256 × 256 texels;
  * per texel, the light's way down through the volumes, crossed in the same box test as Forward+'s pass;
  * four values in RGBA16F: where the volumes' stretch starts and ends (m from the plane), and the optical depth (from
    the same light textures, times each volume's scene shadow factor) halfway down that stretch and at its end;
  * zeros where no volume is.
* **The weather's block** carries the map's frame, after the pushers so that no other field moves: the plane's corner,
  its two sides and the light's direction, as the three dot products the shader needs. It is written while the map is
  on. The Mobile renderer binds the map at 34 (white while there is none).
* **Mobile's scene shader** multiplies the first directional light's shadow by it, as Forward+ multiplies its mask: by
  the light's shadow opacity, under the clouds' shadow's specialization bit (Mobile's bits are all taken; the block says
  which map is on).
  * A point above the volumes' stretch gets no shadow.
  * A point below it gets all of it: the ground under a fire.
  * A point inside it gets the optical depth interpolated through the halfway value: a person in the smoke.
* **Mobile's gas frame starts earlier.** The volumes' frame now begins before the opaque pass, as on Forward+, so that
  their light volumes and the map exist when the opaque pass reads them. It used to begin after that pass. The trace and
  composite still run after the opaque pass. The sky's radiance is taken as it stands then, before this frame's update
  (none before the sky's first frame).
* **The pass split** (decision 0532) now waits for a frame the gas actually begins, not merely for volumes existing.
* Forward+'s conditions apply: volumes with `cast_shadows`, and a first directional light with shadows.

## Measurements

The cloud container, lavapipe, 512x288, Mobile in full precision, the suite's fire scene against Forward+'s golden:

| | mean difference (levels) | pixels more than 16 levels off |
|---|---|---|
| Mobile before | 0.793 | 428 |
| Mobile after | 0.717 | 0 |

* **The picture.** The plume's shadow now lies on the ground beside the fire, as on Forward+. The new Mobile picture
  differs from the old one in 461 pixels, all of them the shadow.
* **Without gas nothing changes.** No other golden moved.
* **The whole suite passes** (89 scenes, 36.5 min, every picture exact): Forward+ and Mobile's other goldens.

Not measured: the map's cost. It is one compute pass of 65 536 threads per frame while smoke casts a shadow, each
crossing at most 8 boxes and reading at most 16 texels. It needs a GPU.

## Decision

KEEP.

Rejected:
* **The volumes' light textures read in Mobile's scene shader.** That is up to 8 more 3D samplers in a stage that
  already holds Mobile's 23 sampled textures, and a box test per volume in every fragment.
* **The optical depth at the end of the stretch alone.** Right for the ground, but a body standing in the smoke would
  be shaded as if under all of it. The halfway value costs nothing more: the four channels of one texel.

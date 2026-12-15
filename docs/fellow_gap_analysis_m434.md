# FellowEngine — where it stands after milestone 434

Status: assessment, 2026-12-15 (a follow-up to `fellow_gap_analysis_m416.md`). Milestones 417-434 ran in the cloud, on
lavapipe (Forward+, Mobile) and llvmpipe (Compatibility), without a GPU. Their subject is still the Compatibility
renderer, the renderer of the web and of older phones. This assessment also measures the Mobile renderer, for the
first time since milestone 385.

## 1. The milestones

| milestone | decision | what changed | checked (levels mean from Forward+) |
|---|---|---|---|
| 417 | 0574 KEEP (off) | `shading/compatibility_linear_sky`: sky shaders in linear light | a panorama sky 27.0 → 0.8 |
| 418 | 0575-0576 KEEP | FellowRain3D's rainbow on Compatibility; the bow over surfaces on Forward+ and Mobile (a depth range bug) | `rain` 5.1 → 1.17 |
| 419 | 0577 KEEP | Compatibility's environment BRDF table from Forward+'s integral | `glossy_horizon` 4.9 → 1.2 |
| 420 | 0578 KEEP (off) | `shading/compatibility_hdr_screen`: the screen texture before tone mapping | `water` 5.9 → 0.44 |
| 421 | 0579 KEEP (off) | `shading/compatibility_linear_materials`: materials in linear light | `hair` 3.5 → 2.3 |
| 422 | 0580 KEEP (off) | `shadows/compatibility_soft_shadows`: lights with a size cast soft shadows | `soft_lights` 2.17 → 1.41 |
| 423 | 0581 KEEP (off) | `shadows/compatibility_shadow_filter`: Forward+'s shadow filter and biases | every shadowed scene |
| 424 | 0582 KEEP (off) | `shading/compatibility_background_color`: clear and colour backgrounds in light | `background_color` (new) |
| 425 | 0583 KEEP (off) | `shading/compatibility_exact_srgb`: the exact sRGB curve | 11 of 17 scenes closer |
| 426 | 0584 KEEP (off) | `post/compatibility_glow`: Forward+'s glow | `glow_levels` 2.08 → 0.81 |
| 427 | 0585 KEEP (off) | `shading/compatibility_sky_debanding`: the sky's debanding in light | 36 of 59 closer |
| 428 | 0586 KEEP | FellowWeathering3D on Compatibility | `weathering` 2.34 → 0.74 |
| 429 | 0587 KEEP | the terrain's grass blades on Compatibility (ribbons with the strands' coverage) | `blades` 3.48 → 1.37 |
| 430 | 0588 KEEP (off) | `shading/compatibility_linear_blending`: the transparent pass blended in light | `rain` 1.14 → 0.28 |
| 431 | 0589 KEEP | FellowHair3D's strands on Compatibility (blended ribbons with the strands' coverage) | `hair_strands` 1.26 → 0.42 |
| 432 | 0590 KEEP (off) | `shadows/compatibility_pixel_normal_bias`: omni and spot normal bias per pixel | `spot_shadows` 3.12 → 0.08 |
| 433 | 0591 KEEP (off) | `shading/compatibility_weather_noise`: the weather's noise from the ripple texture | `snow_patches` 1.36 → 0.57 |
| 434 | 0592 KEEP | the wind, the pushers and the trampling on Compatibility's blades | `blades_wind` (new) 1.51 → 1.41 |

## 2. Compatibility, scene by scene

Every base scene of the suite on Compatibility (llvmpipe), with every Compatibility option on, against Forward+'s
golden (lavapipe), levels mean. The scenes are the 60 of the `base` group at milestone 433 (`blades_wind` came after):

| how far | m416 (54 scenes) | now (60) |
|---|---:|---:|
| under 0.5 | — | **35** |
| under 1 | — | **46** |
| under 2 | 18 | **55** |
| under 8 | 49 | **56** |

* **The mean without the GI scenes** is 0.56. It was 1.17 before milestone 423 and 0.74 after milestone 427.
* **Between 1 and 2.1:**
  * `terrain_holes` 1.01, `terrain` 1.05, `terrain_albedo` 1.12: small differences spread over the whole terrain;
  * `blades` 1.02: the hand-over band (Forward+ dithers the meshes in, Compatibility switches them);
  * `materials` 1.18: the volumetric fog's rings and a metal ball's reflection;
  * `glossy_horizon` 1.20: a grazing sky reflection, brighter by up to 8 levels just below the horizon;
  * `soft_lights` 1.25: the soft shadows' penumbrae and the lit faces;
  * `terrain_vt` 1.51: the virtual texture is compute-only, so Compatibility draws the layers directly;
  * `fire` 1.91: FellowGasVolume3D is compute-only;
  * `screen_light` 2.02: the area light texture's lookup. Solid colours match, so the difference is in where its texels
    are read.
* **GI** (`ies_gi` 16.7, `gi_cover` 19.3, `sun_gi` 21.1, `weather_gi` 36.5): Compatibility draws no GI.

## 3. Mobile, scene by scene (new)

The same 60 scenes on Mobile (lavapipe, full precision) against Forward+'s goldens, with Mobile's FellowEngine options
(`post/volumetric_fog/mobile`):

| how far | Mobile |
|---|---:|
| under 0.5 | 5 |
| under 1 | 34 |
| under 2 | 46 |
| under 6 | 56 |

* **The mean without the GI scenes is 2.88**, five times Compatibility's 0.56: Compatibility had eighteen milestones of
  parity work, Mobile only a few. Without its two light-limit scenes it is about 0.9.
* **`many_lights` 61.9 and `many_lights_fog` 38.4.** Mobile lights an object with at most 8 omni and 8 spot lights,
  chosen per object, as stock Compatibility did before decision 0571's grid. A long road or façade gets the lights
  nearest its centre, not those near the camera. This is the largest gap outside GI on any renderer.
* **Between 2 and 6:** `screen_light` 5.4, `glossy_horizon` 3.4, `glow_levels` 3.1, `shadowed_street` 2.3, `pos_cache`
  2.2, `light_function` 2.2, `blades` and `blades_wind` 2.1, `ripples` 2.1.
* **GI:** `sun_gi` 22.4, `ies_gi` 17.0, `gi_cover` 15.9 (Mobile has no SDFGI); `weather_gi` 3.4.
* Without its fog option, `sun_shafts` is 25.2, `materials` 13.1 and `ies_fog` 9.0. The option exists (milestone 388)
  but is off by default.

## 4. The scores again (judgment, as in m307-m416)

| area | m416 | now | why |
|---|---|---|---|
| the three renderers alike | small (Compatibility), with its options; GI missing | **Compatibility: small, with its options (55 of 60 scenes within 2 levels). Mobile: medium, from its per-object light limit** | Compatibility's remaining gaps outside GI are compute-only features (gas, the virtual texture) and four scenes between 1 and 2 levels. Mobile has fallen behind it. |
| the web and phones (Compatibility's limits) | small-medium | small-medium | The new options add half-float targets (linear blending, the weather's noise) and per-pixel work. Their cost has not been measured on a phone or in a browser. |
| tools for agents and prototyping | small | small | The suite has 294 scenes in 59 groups (201 in 44 at m416). |
| a player's first start, frame pacing, GI, characters | as in m377 | as in m377 | Not worked on. |

## 5. Learned on the way

* **Remove one input before reading code.** `spot_shadows` was 3.12 levels off. With its normal bias at 0 the
  renderers were 0.08 apart, so the shadow maps, filter and depth bias were already right. What was left was where the
  bias is evaluated (decision 0590).
* **Blending happens in some colour space; find which.** The grass blades had the right coverage and still darkened
  the ground twice as much: Compatibility blends after tone mapping and sRGB encoding. The fix was for every
  transparent material, not the blades' shader (decision 0588).
* **A sign can hide for months.** The hair ribbons' pixel size divides by the projection's y scale, which is negative
  where the picture is drawn flipped. The ribbons were drawn under a pixel wide since decision 0248 (decision 0589).
* **Measure the other renderer too.** Fifteen milestones measured only Compatibility, and Mobile drifted to five times
  its distance from Forward+.

## 6. Next

1. **Every light in view on Mobile.** Read the frame's lights from Forward+'s clusters (Mobile has compute) or from a
   grid like decision 0571's, in place of the 8 a kind per object. `many_lights` is 61.9 levels off.
2. **Mobile's other gaps**: `screen_light`, `glossy_horizon`, `glow_levels`, the shadowed scenes (2-5 levels). Several
   may be the same causes Compatibility's options fixed.
3. **Decide (the owner's call):** whether the Compatibility options, and Mobile's fog, should be on by default.
4. **GI on Compatibility and Mobile**, the widest gap left on both (16-37 levels).
5. **FellowGasVolume3D on Compatibility** (`fire`): its simulation as fragment passes, as the water's FFT (decision
   0561).

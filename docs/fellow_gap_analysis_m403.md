# FellowEngine — where it stands after milestone 403

Status: assessment, 2026-12-11 (a follow-up to `fellow_gap_analysis_m397.md`). Milestones 398-403 ran in the cloud, on
lavapipe and llvmpipe, without a GPU by the owner's decision. Their subject is the Compatibility renderer, the renderer
of the web and of older phones: its light, and the features stock Godot does not draw there.

## 1. The milestones

| milestone | decision | what changed | checked (levels mean from Forward+) |
|---|---|---|---|
| 398 | 0555 KEEP (off) | `shading/compatibility_default_material`: the default material with the other renderers' albedo | `lightning` 32.3 → 3.2, `shadows` 23.6 → 6.3 |
| 399 | 0556 KEEP (off) | `lights/compatibility_projectors`: omni and spot lights' projectors (IES profiles, light functions) | `ies_lights` 83.1 → 18.9, `light_function` 28.9 → 1.4 |
| 400 | 0557 KEEP (off) | `lights/compatibility_area_textures`: AreaLight3D's textures, blurred mip levels as the other renderers' | `screen_light` 57.9 → 2.3 |
| 401 | 0558 KEEP (off) | `lights/compatibility_light_function`: the sun's FellowLightFunction3D | `sun_function` 24.2 → 0.8 |
| 402 | 0559 KEEP (off) | `lights/compatibility_linear_sum_all`: every light of the opaque pass summed in linear light | `soft_lights` 38.5 → 1.6, `ies_lights` 18.9 → 0.3 |
| 403 | 0560 KEEP (off) | `shading/compatibility_decals`: decals, as the Mobile renderer draws them | new scene `decals` 3.7 → 0.7, `lights` 8.4 → 7.4 |

Rejected on the way, inside these milestones:
* **Area textures' mip levels left encoded** (33.7 levels; the other renderers' copy decodes each level).
* **Light functions decoded whatever their format** (18.5 levels; the other renderers read L8 as stored).

## 2. Compatibility, scene by scene

Every base scene of the suite (49) on Compatibility (llvmpipe) with every option on — decisions 0552 and 0555-0560 —
against Forward+'s golden (lavapipe), levels mean:

| how far | m397 (0552 alone) | now |
|---|---:|---:|
| under 2 | 2 | **7** |
| under 6 | 12 | **19** |
| under 8 | 24 | **35** |
| under 12 | 29 | **40** |
| under 20 | 37 | **44** |

* **Under 2:** `snow_tracks`, `ies_lights`, `pos_cache`, `sun_function`, `terrain_albedo`, `light_function`,
  `soft_lights`.
* **Still over 12:**
  * GI: `weather_gi` 43.0, `gi_cover` 29.0, `sun_gi` 21.5, `ies_gi` 17.0;
  * volumetric fog: `sun_shafts` 25.7, `materials` 20.6;
  * the FFT water's waves: `water` 16.7;
  * `rain` 15.4 and `ripples` 13.4, whose reflections of the sky differ.

  Stock Godot draws neither fog nor GI on Compatibility.

## 3. The scores again (judgment, as in m307-m397)

| area | m397 | now | why |
|---|---|---|---|
| the three renderers alike | small (Mobile), small-medium (Compatibility) | **small (Mobile), small (Compatibility), with its options** | With its seven options Compatibility draws FellowEngine's light as Forward+ does: light summed in linear light, IES profiles, light functions, textured area lights, the sun's light function, decals. 35 of 49 scenes are within 8 levels, 7 within 2. Off by default, the frame is stock's. Missing: fog, GI, the FFT water's waves. |
| the web and phones (Compatibility's limits) | small-medium | small-medium | Every new sampler sits above a stage's units and is measured at 16 (the `_units` groups). Not run in a browser or on a phone: the cost of the new arrays, passes and the half-float accumulation is not known. |
| far scenery on weak GPUs | small-medium | small-medium | unchanged |
| tools for agents and prototyping | small | small | the suite has 160 scenes in 37 groups |
| a player's first start, frame pacing, GI, many shadowed lights, characters | as in m377 | as in m377 | not worked on: they need the RTX |

## 4. Learned on the way

* **Read what the other renderer reads, not what it should read.** Two of the six milestones stalled at 18-34 levels
  until the RenderingDevice code was read again. One was the area atlas's copy decoding each level. The other was
  `texture_get_rd_texture(…, true)` returning the stored view for L8. Parity means reproducing those choices, including
  the odd ones.
* **Isolate by subtraction.** Cutting a scene down to one light, or taking its texture away, separated what a milestone
  changed from what it did not. `ies_lights` cut to single lights matched Forward+ within 1.2 levels; the rest was the
  sRGB sum of a second shadowed light, which milestone 402 then fixed.
* **One texture array per kind of texture serves every feature.** Projectors, area textures, light functions and decals
  share one class (`FellowProjectors`), differing in format, filter, mip levels and what the copy decodes.
* **A colour attachment is cheaper than a framebuffer change.** Summing every light in linear light needed no new
  render target for the frame: only a second attachment while the opaque pass runs, and one resolve.

## 5. Next

1. **Decide (the owner's call):** whether the seven Compatibility options should be on by default. They change
   Compatibility's picture towards Forward+'s; their cost on a phone and in a browser is not measured:
   * `lights/compatibility_linear_sum`;
   * `shading/compatibility_default_material`;
   * `lights/compatibility_projectors`;
   * `lights/compatibility_area_textures`;
   * `lights/compatibility_light_function`;
   * `lights/compatibility_linear_sum_all`;
   * `shading/compatibility_decals`.
2. **On a phone and in a browser:** the cost of the arrays' copies, the decal and accumulation passes, and the web
   build itself (Emscripten).
3. **In the cloud, Compatibility:**
   * the FFT water's waves (the spectrum and the transforms as fragment passes, or the CPU's waves uploaded);
   * the rain's and ripples' sky reflections;
   * a volumetric fog of its own (a ray march in a post pass: the sun's shafts).
4. **On the RTX:** as in m385.

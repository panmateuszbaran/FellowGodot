# FellowEngine — where it stands after milestone 397

Status: assessment, 2026-12-10 (a follow-up to `fellow_gap_analysis_m385.md`). Milestones 386-397 ran in the cloud, on
lavapipe and llvmpipe, without a GPU by the owner's decision. Their subject is the renderers other than Forward+:
Mobile's last gaps and, above all, Compatibility, the renderer of the web and of older phones.

## 1. The milestones

| milestone | decision | what changed | checked |
|---|---|---|---|
| 386 | 0543 KEEP | MultiMesh instance ranges on Compatibility: impostors and the HLOD's instancing on the web | foliage to impostors 6.90 → 0.65 levels from Forward+ |
| 387 | 0544 KEEP | `proto_beacons`, the kit's weather and fire as play | its play steps pass on the three renderers |
| 388 | 0545 KEEP (off) | volumetric fog on Mobile (`post/volumetric_fog/mobile`) | `sun_shafts` 25.20 → 1.12 levels |
| 389 | 0546 KEEP | positional lights in Mobile's fog | `ies_fog` 7.61 → 0.81 levels |
| 390 | 0547 KEEP | FellowEngine's GL samplers above a stage's units; `debug/gl_texture_units` emulates a 16-unit device | wind plants with five textures at 16 units 3.81 → 0 levels |
| 391 | 0548 KEEP | the weather on surfaces on Compatibility (wet, puddles, frost, snow, shelter) | the rain's effect against Forward+'s 25.74 → 8.97 levels apart |
| 392 | 0549 KEEP | the terrain's layer textures fit 16 units | `terrain` at 16 units 11.00 → 0 levels |
| 393 | 0550 KEEP | the rain's ripples on Compatibility (the kernel as a pass) | the rings' effects correlated at 0.894 |
| 394 | 0551 KEEP | the snow's tracks on Compatibility | the tracks' effects correlated at 0.998 |
| 395 | 0552 KEEP (off) | Compatibility's first shadowed light summed in linear light (`lights/compatibility_linear_sum`) | `snow_tracks` 39.59 → 0.16 levels, `meadow` 15.47 → 4.57 |
| 396 | 0553 KEEP | the terrain's albedo in the colour space Compatibility takes | a terrain beside its colour's plane: 22 → 1 level |
| 397 | 0554 KEEP | a shared colour snippet; the interiors' rooms on Compatibility | `interiors` 13.10 → 4.52 levels (with 0552) |

Rejected on the way: the snippet in the lightning's and the rain drops' shaders (no gain where measured: blended
materials on Compatibility blend in sRGB).

## 2. Compatibility, scene by scene

Every base scene of the suite (49) on Compatibility (llvmpipe) with milestone 395's option on, against Forward+'s
golden (lavapipe), levels mean:

| how far | scenes |
|---|---|
| under 2 | `snow_tracks` 0.16, `terrain_albedo` 1.28 |
| 2-6 | `face`, `interiors`, `meadow`, `terrain`, `terrain_holes`, `spot_shadows`, `terrain_vt`, `impostors`, `blades` (4.1-5.8) |
| 6-8 | `snow`, `ledge_corners`, `stress`, `climb`, `structure`, `cape`, `traversal`, `cloth`, `destruction`, `hair`, `crowd`, `hair_strands`, `pos_cache` |
| 8-20 | `weathering` 8.8, `vehicle_damage` 8.3, `vehicle` 9.6, `snow_patches` 10.4, `lights` 10.7, `ripples` 13.4, `rain` 15.6, `water` 16.7, `fire` 19.9, `weather_gi` 20.0 |
| over 20 | `soft_lights` 21.1, `materials` 21.1, `geometry` and `instances` 23.4, `shadows` 23.6, `sun_function` 24.2, `light_function` 28.9, `gi_cover` 29.0, `lightning` 32.3, `ies_fog` 34.3, `sun_gi` 40.9, `screen_light` 57.9, `ies_gi` 64.1, `sun_shafts` 76.5, `ies_lights` 83.1 |

24 of the 49 are within 8 levels; at milestone 383 Compatibility had no weather, impostors or instance ranges, and its
lighting was a quarter too bright. What remains far is of three kinds:
* **Not drawn on Compatibility:**
  * volumetric fog: `sun_shafts`, `ies_fog`, `materials`;
  * GI: `sun_gi`, `ies_gi`, `weather_gi`, `gi_cover`;
  * FellowEngine's IES profiles: `ies_*`;
  * light functions and projectors: `light_function`, `sun_function`, `screen_light`;
  * the gas: `fire`;
  * the FFT water's waves: `water`.
  Stock Godot draws neither fog nor GI there. The IES profiles, the light functions and the water are FellowEngine's
  own and could be ported, as the weather was.
* **Lighting still apart:**
  * `shadows`, `geometry`, `instances`: a white ground under one sun with cascaded shadows, now 15 % darker on
    Compatibility (in sRGB);
  * `soft_lights`, `lights`: several shadowed lights, whose later passes still add in sRGB;
  * `lightning`: the flash's light.
* **The rest** (6-8 levels) is the renderers' own small differences: the sky's ambient light is a few levels apart,
  with no FellowEngine feature missing.

## 3. The scores again (judgment, as in m307-m385)

| area | m385 | now | why |
|---|---|---|---|
| the three renderers alike | small (Mobile), medium (Compatibility) | **small (Mobile), small-medium (Compatibility)** | Compatibility now has the weather on surfaces with ripples and tracks, impostors and instanced proxies, a terrain that fits a phone's units, and (with `lights/compatibility_linear_sum`) Forward+'s brightness; 24 of 49 scenes within 8 levels. Missing there: fog, GI, IES profiles, light functions, the gas, the FFT water. Mobile has volumetric fog with positional lights (option). |
| the web and phones (Compatibility's limits) | — | **small-medium** | measured under WebGL's 16 texture units (`debug/gl_texture_units`): FellowEngine's samplers above a stage's units, the terrain within them. Not run in a browser here (no Emscripten approved), nor on a phone. |
| far scenery on weak GPUs | small-medium | small-medium | unchanged since m385 on Mobile; Compatibility has the impostors and the HLOD's instancing (milestone 386) |
| tools for agents and prototyping | small | small | `proto_beacons` (milestone 387); the suite has 136 scenes in 27 groups |
| a player's first start, frame pacing, GI, many shadowed lights, characters | as in m377 | as in m377 | not worked on: they need the RTX |

## 4. Learned on the way

* **An emulator for a limit finds bugs a desktop hides.** Limiting llvmpipe to WebGL's 16 texture units
  (`debug/gl_texture_units`) found the wind reading a material's AO texture (milestone 390). It also found the terrain
  needing 22 samplers (milestone 392). Neither showed on a 32-unit desktop, and neither raised an error.
* **"The renderers differ" is a hypothesis, not an explanation.** Compatibility's brightness had been put down to
  stock's renderers since m368. Six small scenes isolated it in an hour: plain light matched, and shadows with a sky did
  not. Stock adds two separately encoded sRGB colours (milestone 395).
* **A fix can make a picture worse against the reference.** Correcting the terrain's albedo moved it further from
  Forward+ until milestone 395's sum was on: the error it had half hidden was in the rest of the frame. The measurement
  that showed the fix was right was the terrain beside a plane of the same colour, in the same frame.
* **A port starts with the colour space.** Compatibility takes ALBEDO and EMISSION as sRGB and passes `source_color`
  undecoded. Every FellowEngine shader that works in linear light needs `FELLOW_COLOR_IN/OUT` there; a constant
  `ALBEDO = vec3(0.2)` draws 50 instead of 124.
* **A compute kernel is often a fragment pass.** Ripples, tracks and trampling all became full-screen passes into
  float textures: the same expressions, the per-group shared values from the CPU, `glGenerateMipmap` for the reductions.

## 5. Next

1. **On a phone and in a browser:** what Compatibility's new passes cost (ripples, tracks: whole-texture passes each
   frame), whether the units above a stage's limit work on real drivers, the web build itself (Emscripten).
2. **On the RTX:** as in m385.
3. **In the cloud, Compatibility:**
   * `lights/compatibility_linear_sum` for every light: the passes into a float buffer, tone mapped once;
   * the cascaded-shadow scenes' 15 % (`shadows`, `geometry`);
   * FellowEngine's IES profiles and light functions in its light passes;
   * the FFT water's spectrum as fragment passes;
   * the colour snippet in the remaining shaders where a scene shows a gain (the burning objects' char, the hair).
4. **Decide:** whether `lights/compatibility_linear_sum` should be on by default. It changes every Compatibility scene
   with a shadowed light, towards Forward+.


# FellowEngine — where it stands after milestone 416

Status: assessment, 2026-12-13 (a follow-up to `fellow_gap_analysis_m403.md`). Milestones 404-416 ran mostly in the
cloud, on lavapipe and llvmpipe; milestones 412-414 also on the laptop's RTX 5070 Ti. Their subject is again the
Compatibility renderer, the renderer of the web and of older phones.

## 1. The milestones

| milestone | decision | what changed | checked (levels mean from Forward+) |
|---|---|---|---|
| 404 | 0561 KEEP | FellowWater3D's FFT waves on Compatibility, its kernels as fragment passes | `water` 16.7 (flat) → 11.8 |
| 405 | 0562 KEEP (off) | `shading/compatibility_sky_radiance`: the sky's radiance in linear light | `ripples` 13.4 → 3.4; 50 scenes 8.38 → 5.87 on average |
| 406 | 0563 KEEP (off) | `shading/compatibility_linear_probes`: reflection probes in linear light | `lights` 4.6 → 2.1 |
| 407 | 0564 KEEP (off) | `shading/compatibility_multiscatter`: the other renderers' environment BRDF and multiscattering | rough metals' light doubled; `ripples` 3.4 → 1.5 |
| 408 | 0565 KEEP (off) | `shading/compatibility_probe_ambient`: probes' ambient light over the environment's | `probe_room` 7.0 → 1.9 |
| 409-410 | 0566-0567 | FellowGodot's icon (the studio's logo) | — |
| 411 | 0568 KEEP (off) | `post/volumetric_fog/compatibility`: the volumetric fog, which stock draws on Forward+ only | `sun_shafts` 25.7 → 0.36, `materials` 14.6 → 1.7 |
| 412 | 0569 KEEP | the first check on a real GPU; the GLES3 shaders' specializations as 64-bit constants (MSVC truncated them) | the RTX's Compatibility pictures within 1.81 of the cloud's (59.6 before) |
| 413 | 0570 KEEP | omni and spot lights in the fog, with shadows and projectors | `ies_fog` 7.6 → 0.87 |
| 414 | 0571 KEEP (off) | `lights/compatibility_light_grid`: every light in view, read per pixel from a grid | `many_lights` 62.9 → 0.18; the Lab on the RTX 34-99 → 2.1-2.5 |
| 415 | 0572 KEEP (off) | `shadows/compatibility_spot_bias`: spot shadows' depth bias as Forward+'s | `shadowed_street` 1.32 → 0.81 |
| 416 | 0573 KEEP | the fog lit by the grid's lights | `many_lights_fog` 756 → 0 pixels over 16 |

## 2. Compatibility, scene by scene

Every base scene of the suite on Compatibility (llvmpipe) with every Compatibility option on (`compatibility_all`'s,
the light grid and the spot bias) against Forward+'s golden (lavapipe), levels mean. The 50 scenes milestone 403
measured:

| how far | m403 | now |
|---|---:|---:|
| under 2 | 7 | **14** |
| under 6 | 19 | **42** |
| under 8 | 35 | **45** |
| under 12 | 40 | **46** |
| under 20 | 44 | **47** |

The mean over the 50 is 4.71 (8.38 at milestone 405, before its option). With the 4 scenes added since (`probe_room`
1.92, `many_lights` 0.18, `shadowed_street` 0.81, `many_lights_fog` 0.44): 54 scenes, 18 under 2, 49 under 8.

* **Under 2:** `snow_tracks`, `ies_lights`, `sun_shafts`, `pos_cache`, `sun_function`, `decals`, `ies_fog`,
  `light_function`, `terrain_albedo`, `shadows`, `ripples`, `materials`, `lights`, `impostors`.
* **Between 2 and 6** (28 scenes, most of them 2.4-3.6): the shared lighting of the scenes without a special light
  (`geometry` 3.3, `crowd` 3.2, `cloth` 3.2), the snow (`snow` 3.1, `snow_patches` 4.1), `meadow` 4.4, `spot_shadows`
  4.6, `fire` 4.8.
* **Between 6 and 12:** `water` 7.1, `rain` 7.6, `hair` 7.7, `hair_strands` 8.0.
* **Over 12, all GI:** `ies_gi` 16.8, `gi_cover` 20.4, `sun_gi` 21.4, `weather_gi` 38.5. Stock Godot draws no GI on
  Compatibility.

## 3. The scores again (judgment, as in m307-m403)

| area | m403 | now | why |
|---|---|---|---|
| the three renderers alike | small (Mobile), small (Compatibility), with its options | **small (Compatibility), with its options; GI missing** | With its 14 options Compatibility draws FellowEngine's light as Forward+ does: the fog, many lights, the sky's and the probes' reflections in linear light, rough metals. 45 of the 50 scenes within 8 levels, 14 within 2. Off by default, the frame is stock's. Missing: GI. |
| the web and phones (Compatibility's limits) | small-medium | small-medium | Every new sampler sits above a stage's units and is measured at 16 (the `_units` groups). The RTX measured the options' cost (milestones 412-414); a phone and a browser have not. |
| Windows builds | — | **found and fixed** | The RTX check found MSVC truncating the scene shader's specializations from bit 32 on (milestone 412): every Windows build since milestone 399 drew those options wrong. GCC never showed it. |
| far scenery on weak GPUs | small-medium | small-medium | unchanged |
| tools for agents and prototyping | small | small | the suite has 201 scenes in 44 groups |
| a player's first start, frame pacing, GI, characters | as in m377 | as in m377 | not worked on |

## 4. Learned on the way

* **Check on the target's compiler and driver, not only on the cloud's.** Fifteen pictures were 3.8-59.6 levels off on
  the RTX: not the GPU, but MSVC making an unscoped enum 32-bit. Its warning (C4309) had been in every Windows build's
  log for twelve milestones.
* **A real scene finds what a test scene does not.** FellowBench's Lights Lab, a street with 240 lights, showed both
  stock's light limits (milestone 414) and its spot shadow bias (milestone 415). The suite's scenes had a handful of
  lights each.
* **Narrow a picture down to one light.** The Lab's banded column came from one spot light of 240. With that light alone
  in the scene, and its bias raised, the cause was clear before any code was read.
* **Reuse a structure where the other renderer reuses it.** Forward+'s fog reads its clusters; once Compatibility had a
  grid, its fog could read it too (milestone 416) with the same lookup.

## 5. Next

1. **Decide (the owner's call):** whether the Compatibility options should be on by default. Their cost was measured on
   the RTX (the twelve of milestone 412: +0.63 ms in the Blend Lab, +0.32 ms in the PBR Lab; the grid: 2.74 ms against
   Forward+'s 2.32 in the Lights Lab); on a phone and in a browser it is not.
2. **GI on Compatibility**, the widest gap left (17-39 levels). Stock has none there. A first step could be the
   lightmaps' and the probes' light only; SDFGI and VoxelGI need compute.
3. **Area lights** in the light grid and the fog.
4. **The hair's and the rain's** remaining 7-8 levels.

# FellowEngine — where it stands after milestone 438

Status: assessment, 2026-12-15 (a follow-up to `fellow_gap_analysis_m434.md`). Milestones 435-438 ran in the cloud, on
lavapipe, without a GPU. Their subject was the Mobile renderer. After milestone 434 it was five times as far from
Forward+ as Compatibility.

## 1. The milestones

| milestone | decision | what changed | checked (levels mean from Forward+) |
|---|---|---|---|
| 435 | 0593 KEEP (off) | `lights/mobile_clusters`: every light in view from Forward+'s clusters, not 8 per object | `many_lights` 61.9 → 1.07 |
| 436 | 0594 KEEP (off) | `post/mobile_float_buffers`: the 3D buffers and the sky's textures in half floats | `glow_levels` 3.12 → 0.61 |
| 437 | 0595 KEEP (off) | `post/mobile_gaussian_mips`: Forward+'s gaussian kernel for the raster mip chains | `screen_light` 5.28 → 0.00 |
| 438 | 0596 KEEP (off) | `shading/mobile_dfg`: Forward+'s DFG table and energy compensation | `glossy_horizon` 2.97 → 0.00 |

## 2. Mobile, scene by scene

Every base scene of the suite on Mobile (lavapipe, full precision) against Forward+'s golden, levels mean. Each
column adds the next milestone's option to those before it, with the volumetric fog (`post/volumetric_fog/mobile`) on
throughout:

| how far | m434 (fog) | m435 | m436 | m437 | **m438** |
|---|---:|---:|---:|---:|---:|
| under 0.001 | 0 | 0 | 0 | 1 | **35** |
| under 0.1 | 0 | 0 | 13 | 14 | **51** |
| under 0.5 | 5 | 5 | 33 | 34 | **56** |
| under 1 | 34 | 35 | 50 | 51 | **57** |
| under 2 | 46 | 48 | 54 | 55 | **57** |
| **mean without GI** | 2.88 | 1.16 | 0.58 | 0.48 | **0.04** |

* **57 of 61 scenes are within 1 level, and 35 within a thousandth.** The only scenes further off are the four GI
  scenes.
* **What is left outside GI:**
  * `glow_levels` 0.61: Mobile's raster glow, a different algorithm from Forward+'s compute glow;
  * `decals` 0.37, `materials` 0.33, `probe_room` 0.31, `water` 0.19, `impostors` 0.17;
  * the rest are under 0.1.
* **GI:** `sun_gi` 21.1, `ies_gi` 16.8, `gi_cover` 16.3, `weather_gi` 2.7. Mobile has no SDFGI.
* **The order mattered.** Most scenes reached a thousandth only with the last option, the environment BRDF, which
  touches every specular surface. Its effect showed only once the light limit, the buffers' precision and the area
  lights' blur had been removed.

## 3. Compatibility

No change since milestone 434. With every Compatibility option it is 0.56 levels from Forward+ without GI. 55 of 60
scenes are within 2 levels. `screen_light` 2.02, `fire` 1.91 (compute-only gas) and `terrain_vt` 1.51 (compute-only
virtual texture) are the largest.

Mobile with its five options (0.04) is now much closer to Forward+ than Compatibility (0.56). Compatibility's own
options ported several Forward+ computations, but it has no compute shaders and blends and stores in its own formats.

## 4. The scores again (judgment, as in m307-m434)

| area | m434 | now | why |
|---|---|---|---|
| the three renderers alike | Compatibility: small, with its options. Mobile: medium, from its light limit | **Mobile: none left outside GI, with its options (57 of 61 within 1 level, 35 within a thousandth). Compatibility: small, with its options** | Mobile's renderer is Forward+'s except where Godot chose cheaper paths for phones; the options undo each choice. |
| the web and phones | small-medium | small-medium | Each Mobile option costs on a phone: cluster passes each frame, twice the colour bandwidth, wider blurs, a texture read. None is measured on a phone. |
| tools for agents and prototyping | small | small | The suite has 313 scenes in 63 groups. |
| a player's first start, frame pacing, GI, characters | as in m377 | as in m377 | Not worked on. |

## 5. Learned on the way

* **A shared format can be every scene's error.** The 10-bit buffer's quantization cost up to a level in nearly every
  Mobile scene. No scene pointed at it alone. The difference images' rings did.
* **Rule out the expensive path before the cheap one.** `glossy_horizon` looked like the radiance filter. Four times the
  samples changed nothing. The environment BRDF, one line of the scene shader, was the whole difference.
* **Port the exact kernel, not a similar one.** Forward+'s compute blur reproduced in a raster pass, with the same tap
  order and edge clamp, made `screen_light` identical to the pixel. An approximation would have left a residue that
  hid the next difference.

## 6. Next

1. **Decide (the owner's call):** which of the Compatibility and Mobile options to turn on by default. Mobile's five
   options and their costs:
   * `post/volumetric_fog/mobile`: the fog's froxel passes;
   * `lights/mobile_clusters`: the cluster passes each frame;
   * `post/mobile_float_buffers`: twice the colour bandwidth;
   * `post/mobile_gaussian_mips`: a wider blur when a chain is made;
   * `shading/mobile_dfg`: one texture read a pixel.

   The last one is nearly free.
2. **Mobile's glow** (`glow_levels` 0.61): Forward+'s glow in raster passes, as decision 0584 did for Compatibility.
3. **GI on Compatibility and Mobile**, the widest gap left on both (16-21 levels).
4. **Compatibility's compute-only features**: FellowGasVolume3D (`fire`) and the virtual texture (`terrain_vt`).
5. **Measure on a phone** when a GPU is back: each Mobile option's cost.

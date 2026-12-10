# FellowEngine — where it stands after milestone 385

Status: assessment, 2026-12-10 (a follow-up to `fellow_gap_analysis_m377.md`). Milestones 378-385 ran in the cloud, on
lavapipe and llvmpipe. The laptop's GPU was prepared for one job (milestone 380's cost on the RTX) and then set aside
by the owner's decision before it ran; there was no phone.

## 1. The milestones

| milestone | decision | what changed | checked |
|---|---|---|---|
| 378 | 0535 KEEP | the sky atmosphere, the volumetric clouds and their shadows on Mobile | the post sky scene 19.89 → 6.60 levels from Forward+ |
| 379 | 0536 KEEP | bloom, light shafts, lens flare, local exposure, white balance, the lens effects on Mobile | the post sky scene 6.62 → 0.92 levels, 0 pixels over 16 |
| 380 | 0537 KEEP | auto exposure on Mobile (`post/exposure/mobile`), stock's raster luminance reduction fixed | a dim room 74.84 → 2.95 levels |
| 381 | 0538 KEEP | the smoke's shadow on the scene on Mobile | the fire scene 428 → 0 pixels over 16 |
| 382 | 0539 KEEP | `FellowHair3D`'s strands on Mobile | `hair_strands` 1.386 → 0.716 levels, 2 525 → 0 pixels |
| 383 | 0540 KEEP | the 43 scenes on Mobile and Compatibility measured; instance ranges fall back where unapplied | Mobile within 2.2 levels in 35 scenes |
| 384 | 0541 KEEP | MultiMesh instance ranges on Mobile, in the vertex shader; impostors baked there with normals | foliage to impostors 6.79 → 0.51 levels, an HLOD 1 110 → 2 pixels |
| 385 | 0542 KEEP | the terrain's grass blades on Mobile | a grass scene 2.70 → 0.65 levels |

## 2. The scores again (judgment, as in m307-m377)

| area | m377 | now | why |
|---|---|---|---|
| the three renderers alike | small-medium | **small (Mobile), medium (Compatibility)** | Mobile now draws every FellowEngine feature the 43 scenes show except the ray-traced effects and the dithered fades. What else separates it from Forward+ is stock Godot's: volumetric fog, SDFGI and VoxelGI, SSR, SSAO, SSIL. Compatibility has the wind and the plants, but no gas, no weather on surfaces, no impostors and no instanced HLOD proxies (decision 0540's fallback). |
| far scenery on weak GPUs | — | **small-medium** | Mobile has the impostors, the HLOD's instancing and the terrain's blades again. Each hand-over is a switch, not Forward+'s dithered band. Compatibility, the web's renderer, draws the meshes to the range. |
| tools for agents and prototyping | small | small | unchanged; the suite has 95 scenes, among them `impostors` and `blades` on two renderers |
| a player's first start, frame pacing, GI, many shadowed lights, characters | as in m377 | as in m377 | not worked on: they need the RTX |

## 3. Learned on the way

* **Measure every scene on every renderer before porting the next feature.** Milestone 383's survey did that for 43
  scenes. A per-feature check would have kept missing the impostors drawn near the camera on Mobile: no scene was
  looking for them.
* **A cull can be a vertex test.** Forward+ culls instances in compute, compacts them and draws them indirectly. Mobile
  gets the same answer from its vertex shader, which already reads each instance's transform. Leaving out the
  MultiMeshes whose box lies wholly out of range takes most of the wasted vertex work back.
* **A debug draw is a Forward+ habit too.** The impostor baker read Forward+'s normal buffer through
  `DEBUG_DRAW_NORMAL_BUFFER`, which Mobile does not draw. No error was raised: Mobile's impostors were baked with flat
  normals and lit as discs. Only a picture against Forward+'s showed it.
* **Stock's own code has faults the comparison finds.** Stock's raster luminance reduction read a quarter of each
  block (milestone 380): Mobile's auto exposure was 17.6 levels darker than Forward+'s until it was fixed.

## 4. Next

1. **On a phone:** what Mobile's vertex-shader ranges, raster composites and post passes cost; whether half precision
   loses the sun.
2. **On the RTX:** the first start on a fresh driver, the pushers' and trampling's cost (open since m355 and m368).
3. **In the cloud:**
   * instance ranges on Compatibility, with the same vertex test in its scene shader: the impostors and the HLOD's
     instancing on the web's renderer;
   * dithered hand-overs on Mobile: a fourth specialization word for decision 0256's dither, or a per-instance switch
     spread over the band;
   * an example game that uses the kit's weather and fire (open from m377).

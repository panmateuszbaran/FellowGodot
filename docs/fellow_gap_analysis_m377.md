# FellowEngine — where it stands after milestone 377

Status: assessment, 2026-12-09 (a follow-up to `fellow_gap_analysis_m368.md`). Milestones 369-377 all ran in the cloud,
on lavapipe, llvmpipe and the CPU. There was no RTX session and no phone.

## 1. The milestones

| milestone | decision | what changed | checked |
|---|---|---|---|
| 369 | 0526 KEEP (tools) | `regression.py renderers`: FellowEngine's 43 scenes on Mobile and Compatibility | errors; a sheet beside Forward+'s goldens |
| 370 | 0527 KEEP (tools) | `fellow_agent.py play --renderers`: a game's steps on several renderers | the racing example on three renderers |
| 371 | 0528 KEEP (tools) | Mobile's and Compatibility's goldens | exact checks of the shared scene code |
| 372 | 0529 KEEP (tools) | the kit's cars leave tracks in grass | 1 961 pixels in the car's path |
| 373 | 0530 KEEP | the weather on surfaces on Mobile (wet, puddles, frost, snow and its tracks, weathering) | Mobile's rain 29.8 → 4.8 levels from Forward+, snow 18.9 → 0.21 |
| 374 | 0531 KEEP (tools) | `P.weather()`; footprints and grooves in the kit's snow; moving things left out of the rain's shelter | a car's bare patch (1 827 pixels) gone |
| 375 | 0532 KEEP | gas volumes drawn on Mobile (a raster composite) | the fire scene 2 067 → 380 pixels off |
| 376 | 0533 KEEP | rainbows on Mobile (the same pattern) | Mobile's rain 4.78 → 1.04 levels, 0 pixels over 16 |
| 377 | 0534 KEEP (tools) | `P.fire()` | four fires on Forward+ and Mobile |

## 2. The scores again (judgment, as in m307-m368)

| area | m368 | now | why |
|---|---|---|---|
| the three renderers alike | medium | **small-medium** | Mobile now has everything a game's weather and fire need: wind, pushed and trampled plants, sheen, wet streets, puddles, frost, snow with tracks, weathering, smoke, fire and rainbows. Mobile still lacks the volumetric clouds and the atmosphere (with the rain shafts that hang from them), the smoke's shadow on the scene, the strands (hair, the terrain's grass blades) and the ray-traced effects. Compatibility has the wind and the plants, but no gas (its simulation is compute) and no weather on surfaces (its textures come from compute, and three more samplers would leave a 16-unit device no room for a material's). |
| tools for agents and prototyping | small-medium | **small** | a prototype gets weather, fire and tracks in one line each, and its steps run on all three renderers against goldens. Not yet: a web export to share (Emscripten). |
| vegetation near the camera | small-medium | small-medium | unchanged, except that cars now trample grass too |
| a player's first start, frame pacing, GI, many shadowed lights, characters | as in m368 | as in m368 | not worked on: they need the RTX |

## 3. Learned on the way

* **A storage image is a Forward+ habit.** Forward+'s effects write their results into the colour buffer from compute
  passes. Mobile's colour buffer is an attachment, as tilers want, so each such effect needs a raster pass that blends
  its result in. The pattern now exists twice (the gas and the rainbow): the compute arithmetic in an include or
  copied, a full-screen triangle, a blend, and the light divided by Mobile's luminance multiplier.
* **Every such effect splits Mobile's pass.** Mobile merges its transparent pass and its post-processing into the
  opaque pass as subpasses. Anything drawn between opaque and transparent ends that, and on a tiler the colour buffer
  then goes to memory and back. The gas and the rainbow pay this only in the frames that show them. How much it costs
  needs a phone.
* **A heightfield sees what moves.** The rain's shelter is drawn from above whenever it moves with the camera, and it
  drew the car standing under it as a roof: a bare patch stayed in the snow. Thin things were already eroded away;
  cars and boulders need a render layer the mask leaves out. Looking at the snow found it, not a statistic.
* **Moving code keeps pictures exact.** Three times Forward+'s code moved into a shared include or the shared renderer
  (the weather on surfaces, the effects' lighting, the rainbow), and each time Forward+'s goldens stayed bit for bit.
  The suite makes such moves cheap to trust.

## 4. Next

1. **On a phone:** what a frame with smoke or a rainbow costs on Mobile; Mobile's half precision (does the sun go
   missing as it does on lavapipe?).
2. **On the RTX:** the first start on a fresh driver, and the pushers' and trampling's cost (both still open from
   m355 and m368).
3. **In the cloud:**
   * the volumetric clouds and the atmosphere on Mobile, with the same raster pattern; their cost on a phone decides
     whether they should be there at all;
   * an example game that uses the kit's weather and fire.

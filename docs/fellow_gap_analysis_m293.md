# FellowEngine — where it stands after milestone 293

Status: assessment, 2026-11-30 (a follow-up to `fellow_gap_analysis_m283.md`). The owner, in the evening: keep working,
without the GPU; then, at 01:28: "kontynuuj z GPU". Milestones 284-287 ran on the cloud's CPU Vulkan driver (lavapipe);
288-293 on the RTX 5070 Ti laptop at 1080p as well.

## 1. The milestones

| milestone | decision | what changed | checked |
|---|---|---|---|
| 284 | 0424 KEEP | the strands' ambient light from SDFGI's probes (hair in a room takes the room's light) | lavapipe: within 1-4 levels of the ribbons |
| 285 | 0425 KEEP | the showcase's façade shader without `textureQueryLod()` under Compatibility | every showcase shader compiles under all three renderers |
| 286 | 0426 KEEP | the people's strand guides traced again (the scalp's sphere fitted, ponytails steered); `FellowHair3D.hold_distance` | the guides on the heads; the showcase's strands stay off (patchier than the cards) |
| 287 | 0427 KEEP | the hair's light calibrated against a matte surface (its lobes 3-8 times too bright) | every FellowHair3D browner, less sheen; goldens blessed |
| 288 | 0428 KEEP | the strands timed on the RTX; a points pass; rasterized a 16 × 16 tile at a time in shared memory | close up the strand passes 5.2 → 2.0 ms (the frame 2.7, the ribbons 2.0) |
| 289 | 0429 KEEP | dense tiles split across workgroups | four heads as a group 2.5 → 2.14 ms of frame (the ribbons 1.88) |
| 290 | 0430-0432 KEEP | the showcase looked at on the RTX: Giulia's gown walks as a skirt; the brazier tamed (half-metre flames, a faint plume); a crash with a soft-shadowed omni light fixed (persistent instance data); the osteria's chandelier casts no shadow | every phase of the walk; the brazier followed 16-44 s; the crash's addresses named with a linker map |
| 291 | 0433 REJECT | the screen gather's contact detail (GTAO's integral within 0.3 m) | against the path tracer (22 cameras): 0.37 stops off a pixel against the gather's 0.35; +0.6 ms |
| 292 | 0434 KEEP | a screen trace before the distance field: each probe ray's first 1.5 m through the depth buffer | 0.35 → 0.34 stops (first bounce 0.35 → 0.32), 16 of 22 cameras better, no leak, no GPU time |
| 293 | 0435 KEEP, 0436 | the osteria's thin dark arches (the building's own openings through its walls); the brazier's rain view's lost GPU traced to a sized omni light | see below |

The regression suite: 49 of 49 exact after each rendering change; the release template's pictures the editor build's.

## 2. The scores again (judgment, as in m230, m239, m273)

| area | m283 | now | why |
|---|---|---|---|
| GI | medium | medium | measured for the first time against a path tracer over 22 cameras of five scenes (milestones 291-292): the SDF gather 0.34 stops off a pixel, its interiors right (GI Lab's room 0.17), outdoor shade 0.5-1 stop too dark where thin cloth (GI Arcade's curtains, awnings) is voxelized as solid blocks — the path tracer sees about half of it as open. SSAO and SSIL on top of the gather move it away from the truth (0.37, 0.38). Lumen's surface cache and its software traces of mesh distance fields see thin geometry as it is; SDFGI's 0.2 m cells cannot |
| characters as seen | medium | medium | strands timed: as a group 1.14 times the ribbons' frame, close up 1.35 (2.7 against 2.0 ms) — still not the default; the hair's light calibrated; Giulia's gown no longer parts over her legs. The people's hair is still cards in the showcase |
| many shadowed lights | medium | medium | a sized omni light (soft shadows) costs 1-2 ms in the osteria and, with the brazier's smoke in the storm, loses the GPU in 15 of 40 runs of its view (decision 0436): the showcase's lights stay points |
| stability on the GPU | (not scored) | **open issue** | decision 0436: NVIDIA's Xid 13 (`SKEDCHECK36_DEPENDENCE_COUNTER_UNDERFLOW`) and a reset at the first frame drawn after seconds of none, with a soft-shadowed omni light in the frame and the brazier's smoke drawn in the storm; reproducible on the RTX (30 of 93 runs whatever else was off), none with FellowEngine's renderer or the gas's rendering off, the brazier's smoke hidden or in clear weather; not yet explained |
| vegetation near the camera | medium | medium | the blades timed: 2.3 times the meshes' cost (1.98 against 0.85 ms); the meshes stay the default |

The other areas as in m273 and m283.

## 3. Not done, and why

* **Thin cloth in SDFGI** (decision 0434): curtains, awnings and banners as partial cover in the cells (a ray through a
  thin surface's voxels passing with a probability, or their voxels marked thin and skipped by the gather's rays past a
  first hit). The arcade's gallery measured: solid voxels −0.67 stops, none +0.76 — the truth half-way. A change to
  SDFGI's voxelization (stock code), the next GI step.
* **The lost GPU** (decision 0436): narrowed to a sized omni light in the frame and the brazier's smoke drawn in the
  storm (any of them away: none lost in 12-14 runs each) but to none of five of the renderer's features on the light's
  path alone (persistent instance data, the positional shadow cache, their max-mip, batched taps, stable scene bits),
  nor of the rain's parts (wetness, splashes, drops), the clouds or the other smoke. The next step is the Khronos
  validation layer on the RTX itself (the cloud's lavapipe runs out of memory on the showcase with it), or NVIDIA's
  Aftermath to name the faulting shader; then the gas rendering's passes one at a time.
* **The showcase's SSAO and SSIL over its gather**: the same to the eye without them, 0.3-0.4 ms less, and closer to the
  path tracer — the owner's look, left as it is (decision 0433).
* **The strands as defaults**: 1.14-1.35 times the ribbons' frame; the bins (0.5 ms) and the tiles' double
  rasterization (milestone 289's next) before that.

## 4. Next

1. Decision 0436's cause: the validation layer (core, synchronization, GPU-assisted) on the RTX with the light sized;
   then the fix, and the chandelier's soft shadows back if they are worth their 1-2 ms.
2. Thin cloth as partial cover in SDFGI (the arcade's gallery, the showcase's awnings).
3. From m273's list: local lights' shadows the virtual way (the osteria's fire and lamps, the square at night).

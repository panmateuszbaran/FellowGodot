# FellowEngine — where it stands after milestone 327

Status: assessment, 2026-12-05 (a follow-up to `fellow_gap_analysis_m320.md`). Milestones 321-322 and 324-327 in the
cloud; 323, 325 and 326 timed on the RTX (the owner: the GPU again on the 5th, paused again after milestone 326).

## 1. The milestones

| milestone | decision | what changed | checked |
|---|---|---|---|
| 321 | 0473 KEEP | `FellowLightFunction3D`: a sun's light function (a canopy's dappled shade, clouds' shadows) | lavapipe, against the texture sampled by hand: 0.19 % of the light on average |
| 322 | 0474 KEEP (on) | the sun's light function in the volumetric fog (shafts through a canopy) | the fog 0.5022 of the fog without (0.503 expected) |
| 323 | 0475 KEEP | milestones 314-324 on the RTX; a light's projector replaced when only the light held the old one: no error (stock) | the osteria: the local maps' half taps −0.63 ms, their update a quarter, the render thread −0.31 ms; 315-324's features within 0.15 ms |
| 324 | 0476 KEEP (on) | the sun's light function in SDFGI's light | the pixels lit by the bounces alone 0.501 (1.000 without) |
| 325 | 0477 KEEP | a screen's blur textures kept from frame to frame | RTX: sixteen large screens 1.58 → 1.48 ms of the render thread, the same pixels |
| 326 | 0478 REJECTED | where the local maps' 2 ms go; the soft filter's page read once (no faster, reverted) | RTX: the opaque pass's lookup +1.07 ms, the pages drawn +0.72, marked +0.20 |
| 327 | 0479 KEEP | the sun's light function in the Mobile renderer | 0.683 → 0.0031 of the light against the texture |

## 2. The scores again (judgment, as in m307, m314 and m320)

| area | m320 | now | why |
|---|---|---|---|
| local lights' look | small | **small** | the sun's light function too (surfaces, fog, SDFGI, Mobile); all of it timed on the RTX within 0.15 ms of the osteria's frame. Missing: IES profiles in LightmapGI's bake, a light function in VoxelGI |
| many shadowed lights | small-medium | small-medium | the local virtual maps (an option) still 2.0 ms over the atlas in the osteria: the lookup 1.07 ms, the pages drawn 0.72 |
| GI, characters, vegetation, geometric detail, tools and content | as in m307 | as in m307 | not worked on |

## 3. Learned on the way

* **Measure where before what**: the pass timestamps put the local maps' cost in the opaque pass's lookup; the obvious
  suspect (each tap's page-table read, then the blocker search) was neither — 0.05 and under 0.1 ms of 1.07.
* **The first run of a new build compiles its pipelines** (the osteria's first frames 22 ms a frame): jobs interleave
  four runs and leave the first out; a cloud check right after another build's run may draw nothing yet.
* **Stock's frees come first**: Light3D lets go of a texture before telling the server, so a texture only the light held
  is freed (and out of its atlas) before the server's removal.

## 4. Next

1. When the GPU may be used: decision 0463's experiment 23 again (the lookup compiled, never run) — the lookup's work
   against its code's weight on the whole colour shader; then the pages drawn (the room's people, 25 passes a frame).
2. The areas not worked on since m293, the largest visible gaps now: GI's thin geometry and small rooms (Lumen's
   surface cache sees them), the people's hair as strands by default, vegetation near the camera.

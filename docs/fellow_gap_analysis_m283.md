# FellowEngine — where it stands after milestone 283

Status: assessment, 2026-11-29 (a follow-up to `fellow_gap_analysis_m273.md`). The owner, in the morning: is there a
strand renderer for grass or hair? Then: keep working, without the GPU for now. Milestones 278-283 answer the question;
they ran on the cloud's CPU Vulkan driver (lavapipe) alone, so every picture below is exact and every time relative.

## 1. The milestones

| milestone | decision | what changed | checked (lavapipe) |
|---|---|---|---|
| 278 | 0418 KEEP (option) | `FellowHair3D.render_mode` STRANDS: a compute rasterizer — each segment a line of its true width, its coverage added up as optical depth (integer atomics: order-independent, exact), its light averaged with the nearest strands weighing most, composited before the transparent pass, motion vectors about the strands; the ribbons cast the shadows | the dithered ribbons' speckle and holes gone; the check's means within 2-20 levels; lavapipe's frame 15-38 % shorter |
| 279 | 0419 KEEP | the strands lit by omni and spot lights too (the first eight reaching each hair, their shadow atlas read once) | an omni or spot lamp, with a board's shadow over half the head: within 1-5 levels of the ribbons |
| 280 | 0420 KEEP | the strands' depth written where they cover half a pixel: smoke, glass and TAA see the hair | a transparent pane behind the head no longer tints the hair (a fringe at its thin edges remains) |
| 281 | 0421 KEEP | the strands fogged as surfaces are (the environment's fog, the volumetric fog) | within 0.3-2.4 levels of the ribbons in fog |
| 282 | 0422 KEEP (option) | `FellowTerrainFoliage.strand_range`: grass near the camera as tufts of blades made on the GPU and drawn by the same rasterizer; the meshes come in, dithered, beyond and cast the shadows | tufts of thin curved blades within 16-20 m, the meshes beyond |
| 283 | 0423 KEEP | the blades bend and sway in FellowEngine's wind and gusts as the `fellow_wind` plants do | the tufts lean by the gust at their place |

Also: `bench/strands_bench.gd` (ribbons against strands, meshes against blades, alternating in one process, with the
strands' own GPU pass) — ready for the RTX. The regression suite has 49 scenes now (`hair_strands` new), exact after
every milestone.

## 2. The scores again

| area | m273 | now | why |
|---|---|---|---|
| characters as seen | medium | medium | hair can be drawn as strands with their coverage (Unreal's strands are rasterized the same way: a visibility pass, coverage, compositing), lit by every light and shadow, fogged, in the depth buffer; the showcase's people still wear their cards — their traced guides (`<name>_hair.json`) live on the laptop, and the strands' GPU time is not known |
| vegetation near the camera | (not scored) | medium | grass blades with their coverage near the camera in the wind's gusts, the meshes beyond; the blades take their light from the sky and the lights, not from the GI (SDFGI), so a meadow in shade is lit by the sky's ambient |

The other areas as in m273.

## 3. Not done, and why

* **The GPU's time** of the strands (hair close up: 240 000 segments a frame for 10 000 strands; a meadow's blades) —
  the reason the ribbons and the meshes stay the defaults. `strands_bench.gd` measures it.
* **GI for the strands**: their ambient light is the environment's (sky and ambient colour), not SDFGI's or the ray-traced
  GI's: hair under an arcade or in the osteria would be lit as outdoors. The scene shader's GI code is not reusable as it
  stands from a compute shader; the next step for hair indoors.
* **Order-independent transparency**: where the strands cover a pixel only partly, what was behind them before the
  transparent pass shows (decision 0420's fringe).
* **The showcase**: its people's hair as strands (the traced guides) and its meadow's `strand_range`, once the RTX has
  timed both.

## 4. Next

1. On the RTX: `strands_bench.gd` (both modes, 1080p), then the showcase's people with `strand_hair` and the strands,
   and the meadow with `strand_range`; whether the strands become the defaults.
2. (Done in milestone 284, decision 0424: the strands' ambient from SDFGI's probes.)
3. Then m273's list: local lights' shadows the virtual way; the screen gather's contact detail.

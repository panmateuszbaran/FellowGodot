# 0438 — GI on lavapipe against the RTX: the path tracer agrees, SDFGI's bounces do not

Status: **KEEP; its rule withdrawn by decision 0440** (milestone 296: the split was an 8-bit filtering precision in SDFGI's
shadow march, fixed by `rendering/fellow/sdfgi/precise`; no engine change here) · Branch `fellow/geometry` · Tools:
`benchmarks/project/scenes/gi_arcade.gd` (`--arcade_curtains_pair=1`), `benchmarks/tools/gi_reference_compare.py` ·
Check: GI Arcade and GI Lab on lavapipe (Mesa 25.2.8, llvmpipe with LLVM 20.1.2) at 320 × 180 and 640 × 360 against the
RTX 5070 Ti laptop's captures of milestones 178, 291 and 292 (sessions `m178_f537_platform`, `m291a_capture`, 1280 ×
720, 600 frames), their EXRs read from the laptop's disk (its GPU not used)

## Problem

Milestone 294 measured thin covers (decision 0437) on lavapipe, the path tracer's reference included, and found GI
Arcade's gallery with its curtains voxelized 1.57 stops too dark and with them left out of SDFGI 0.15 too bright. On
the RTX (decision 0434) the same arms were −0.67 and +0.76: the truth half-way there, nearly at "left out" on
lavapipe. Which platform's numbers hold?

## What was checked

**lavapipe's ray queries.** llvmpipe reports `rayTracingPositionFetch` (its path tracer takes the hit triangles' normals
as the RTX's does), and it honours the instances' facing-cull-disabled flag: GI Arcade's traced sun shadows (rays that
cull front faces) are the same pixels with each curtain one double-sided surface or two one-sided ones facing either
way (`--arcade_curtains_pair=1`), and the curtains cast them.

**Resolution and settling.** The gallery and the shutters at 640 × 360 instead of 320 × 180: −1.68 / −1.83 (voxelized),
+0.08 / +0.25 (left out), −0.67 / −0.79 (under covers) — within 0.1 of the smaller picture. After 600 frames instead of
240: within 0.02.

**The two references, image against image** (bias / error in stops over 4 × 4-pixel blocks at the same camera, lavapipe
against the RTX):

| | GI Arcade: along | tree | gallery | shutters | GI Lab: room (16 bounces) | room (1 bounce) |
|---|---:|---:|---:|---:|---:|---:|
| the path tracer | −0.01 / 0.02 | −0.02 / 0.03 | −0.03 / 0.07 | +0.00 / 0.04 | −0.01 / 0.05 | −0.02 / 0.09 |

They agree. **The engine's pictures do not** (the same settings on both, lavapipe against the RTX):

| | along | tree | gallery | shutters | GI Lab: room | room, dark side | outside | overview |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| the gather, curtains voxelized | −0.10 | −0.09 | **−1.03** | **−1.09** | | | | |
| the gather, curtains left out | | | −0.70 | −0.65 | | | | |
| the gather (no screen trace) | | | | | **−0.86** | **−0.74** | −0.06 | −0.06 |

Outdoors within 0.1; inside, where the light comes from bounces, lavapipe is 0.7-1.1 stops darker.

**By bounce** (GI Lab, against the reference of as many bounces):

| | room: lavapipe | room: RTX | dark side: lavapipe | dark side: RTX |
|---|---:|---:|---:|---:|
| the first bounce: the gather, SDFGI's bounce feedback 0, against one bounce | −0.13 / 0.43 | +0.03 / 0.26 | −0.06 / 0.36 | +0.06 / 0.20 |
| SDFGI with its bounces, against sixteen | **−0.74** / 0.97 | **+0.73** / 0.80 | **−0.62** / 0.86 | **+0.65** / 0.72 |

(the RTX's SDFGI row is milestone 178's build, job f537; milestone 179 found the same split for stock SDFGI, and with
the render graph's full barriers). The first bounce nearly agrees; SDFGI's further bounces (its probes' light fed back
into its cells) split by about 1.4 stops in a room — too dark on lavapipe, too bright on the RTX.

Not the cause: a NaN or infinity in SDFGI's probe rays (every non-finite ray light zeroed in `sdfgi_integrate.glsl`:
not one pixel changed on lavapipe), the two invalid Vulkan uses in stock SDFGI that the validation layer found (decision
0439: its probes' sky sampled through a view of the wrong type, its occlusion in a format lavapipe lacks — fixed, the
room −0.74 → −0.75), FellowEngine's async compute (off by default), the builds (without covers and with
the screen trace off the gather traces as it did in milestone 291, the RTX's GI Lab arm; milestone 179 found the same
split with one build on both).

## Decision

KEEP, as a rule for GI measurements in the cloud: lavapipe's path tracer is a reference to trust; lavapipe's GI numbers
are trusted for the first bounce (SDFGI's bounce feedback 0 against `raytracing_gi_reference=1`), outdoors, and as
comparisons between arms on lavapipe; an interior's absolute numbers come from the RTX. Decision 0437's covers keep
their place between the curtains voxelized and left out (58 % of the way on lavapipe), but the truth's place on lavapipe
(96 %) is lavapipe's dark bounces, not the cloth: the RTX's reference of the three arms decides.

Open: SDFGI's bounce feedback differs between the drivers (stock code). Next, on the RTX with the current build, the
bounce split above (SDFGI with feedback 0 and 0.5 against one and sixteen bounces); then SDFGI's probe textures
(`lightprobe_history`, `lightprobe_average`, the octahedral irradiance) and its cells' light read back at the same frame
on both and compared texel by texel.

## Afterwards (milestone 296, decision 0440)

The attribution above was wrong: the "first bounce" compared was FellowEngine's screen gather's, not SDFGI's. SDFGI's
own first bounce (its bounce feedback 0 against one bounce) was −0.04 on lavapipe and +0.97 on the RTX: the split is in
SDFGI's cells, not its feedback. Its shadow rays stop within a thousandth of a cell of a surface, and lavapipe filters
the 8-bit distance field at 8 bits: a sun ray's first sample beside a sunlit wall rounded to a hit, the walls facing the
sun unlit in SDFGI's cells (the RTX lit them); unlit cells' anisotropy was also 1 on lavapipe and 0 on the RTX (0 / 0 in
a UNORM texture). With `rendering/fellow/sdfgi/precise` (on) lavapipe's GI Lab is the RTX's within 0.1 stops, and the
rule above — interiors' absolute numbers from the RTX — no longer applies.

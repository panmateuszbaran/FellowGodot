# FellowEngine — where it stands after milestone 307

Status: assessment, 2026-12-03 (a follow-up to `fellow_gap_analysis_m293.md`). Milestones 294-299 and 302-307 ran on the
cloud's CPU Vulkan driver (lavapipe); 298 and 300-301 on the RTX 5070 Ti laptop at 1080p too. The owner, at 11:17
today: on without the GPU.

## 1. The milestones

| milestone | decisions | what changed | checked |
|---|---|---|---|
| 294 | 0437 KEEP | `FellowGICover3D`: thin cloth as partial cover in SDFGI's cells (a coverage mask on the cloth's mid-plane) | GI Arcade against the path tracer: 0.89 → 0.38 stops off a pixel (with the screen gather) |
| 295 | 0438, 0439 | GI on lavapipe against the RTX; two invalid Vulkan uses in stock SDFGI fixed | the validation layer |
| 296 | 0440 KEEP | SDFGI's distance field in 16 bits: the same on every driver (decision 0438's 1.4-stop split gone) | SDFGI's state dumped on both drivers |
| 297 | 0441 KEEP | SDFGI's probes at pi, not 4 (every probe 27 % too bright) | GI Lab's room 0.78 → 0.34 stops above the path tracer |
| 298 | 0442-0446 KEEP | decision 0436's lost GPU found and fixed: barriers before indirect dispatches (NVIDIA's driver); the render graph's usages and present semaphores | RTX: 8 of 20 runs lost → 0 of 20 |
| 299 | 0447, 0448 KEEP | SDFGI's probes inside walls weighed as occluded; a frame's writes made visible to the next | GI Lab 0.54 → 0.41 stops, GI Arcade 0.39 → 0.33 |
| 300-302 | 0449-0452 | SDFGI's remaining room error measured (rejections); a sized omni light's cost (0.8-0.9 ms) and two ways to cut it (one option, one rejected); the probes' weights once per probe | RTX: the GI pass −0.05 ms |
| 303-305 | 0453-0456 KEEP | sized lights as sphere lights: highlights (base lobe, clearcoat), diffuse; the osteria's chandelier sized | against 256-512 point lights through or on the light: errors 3-13 times smaller |
| 306 | 0457 KEEP | positional PCSS without the receiver's own blockers | the filter in 20 % of the PCSS calls instead of 76 %, lit faces' speckle gone |
| 307 | 0458 KEEP | decision 0456's terminator no longer cut by the backfacing skip | the largest error 50 → 21 levels |

The regression suite: 56 pictures, exact after each rendering change (`gi_cover` within its known one level).

## 2. The scores again (judgment, as in m230, m239, m273, m283, m293)

| area | m293 | now | why |
|---|---|---|---|
| GI | medium | medium | rooms within 0.33-0.41 stops of the path tracer (0.54 before 299), thin cloth as cover, the same on every driver. Still voxels: Lumen's surface cache and mesh distance fields see thin geometry and small rooms better |
| stability on the GPU | open issue | **fixed** | decision 0446; 41 runs of the osteria with the chandelier sized, none lost |
| lights with a size | (not scored) | **small** | sphere lights as Unreal's (representative point and energy, the horizon's spline, clearcoat); soft shadows that no longer compare a surface with itself. The cost on the RTX (0.8-0.9 ms before 0457) to measure again |
| many shadowed lights | medium | medium | cached static faces, a budget, soft shadows cheaper (0457, to be timed); no virtual shadow maps for local lights, no contact shadows for them |
| characters, vegetation, geometric detail, tools and content | as in m293 | as in m293 | not worked on |

## 3. Not done, and why

* **The showcase on lavapipe**: the cloud's container (7 GB, no swap) runs out of memory rendering it at 640 × 360,
  so its look is checked only on the RTX. Lab scenes stand in.
* **The sun's disk as a sphere's lobe** (decision 0455): left off; a point light is closer to the reference at 2.5°.

## 4. Next

1. Job m306a on the RTX when the GPU may be used: decisions 0453-0458 in the osteria (GPU time, frames).
2. Local lights' shadows the virtual way (the osteria's lamps and fire, the square at night): pages of a virtual map
   per spot light and per omni light's face from the sun's pool, marked by the pixels in their range.
3. Contact shadows for local lights (a short march in the depth buffer towards the light), for what their maps'
   texels miss.

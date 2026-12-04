# FellowEngine — where it stands after milestone 314

Status: assessment, 2026-12-04 (a follow-up to `fellow_gap_analysis_m307.md`). Milestones 308-311 and 314 ran in the
cloud (lavapipe); 312-313 on the RTX 5070 Ti laptop at 1080p as well (jobs m306b-m313a). The owner, this morning, after
the laptop's Windows updates: on without the GPU for now.

## 1. The milestones

| milestone | decisions | what changed | checked |
|---|---|---|---|
| 308 | 0459 KEEP (option) | virtual shadow maps for spot lights: pages of an 8192-texel map and its mips from a pool of their own, marked by the pixels in the light's range, drawn when new or when a caster over them changes | lavapipe: thin casters (a fence of 3 cm slats, a lattice of 2 cm bars) whole where the atlas loses them |
| 309 | 0460 KEEP (option) | omni lights through six such maps, one per cube face | the poles' shadows across the faces' seams |
| 310 | 0461 KEEP (option) | sized lights' soft shadows through the maps (PCSS in the map's tangent space) | against 64 points through the light's ball: the lattice 4.04 → 1.51 levels, the fence 9.78 → 2.29 |
| 311 | 0462 KEEP | the maps' update follows what changes | an omni light at rest 198-249 → 48-52 µs |
| 312 | 0463 KEEP | static layers apart from the dynamic casters; no atomics in the colour passes (they had cost the opaque pass its early depth test) | RTX, the osteria through the maps 47.4 → 11.1-12.4 ms (the atlas 8.7-9.5) |
| 313 | 0464 KEEP (option) | contact shadows for omni and spot lights | lavapipe: feet darkened, no lit face shadowed by itself; RTX +0.6 ms |
| 314 | 0465, 0466 KEEP | the local soft filter's half taps under TAA; the maps' update a third (resident pages as bits, lights before faces, tables in place) | lavapipe: 207-237 → 59-82 µs for an omni light among a crowd |

The regression suite: 63 pictures (the new group `contact_local`), exact after each rendering change (`gi_cover` within
its known one level).

## 2. The scores again (judgment, as in m230, m239, m273, m283, m293, m307)

| area | m307 | now | why |
|---|---|---|---|
| many shadowed lights | medium | **small-medium** | spot and omni lights can shadow through virtual maps (a texel per pixel, thin casters whole, soft from the light's size against a 64-light reference) and have contact shadows; both off by default: through the maps the osteria costs 2.5-3 ms more than the atlas on the RTX (the soft lookup 2.2 ms, the maps' passes 0.6) and the render thread 0.7 ms (before decision 0466); a moving light (a fire's) keeps the atlas; Unreal's local lights' virtual maps are drawn with Nanite and its own culling, and are the default there |
| lights with a size | small | small | soft shadows through the maps now too (310) |
| GI, characters, vegetation, geometric detail, tools and content | as in m307 | as in m307 | not worked on |

## 3. Learned on the way

* **An atomic in a fragment shader costs the opaque pass its early depth test** (decision 0463): the GPU must run the
  shader for every fragment, hidden or not, once it has side effects. The local maps' colour-pass requests made the
  osteria's opaque pass ten times slower (3.2 → 32 ms) while costing the lab's simple scenes almost nothing — a cost
  that shows only with overdraw. The lookup's own code (never run, experiment 23) and its unrolled loops (24) were
  cleared first; the timestamps and three shader experiments found it in a day of jobs.
* **The cloud's lab misses overdraw**: its scenes are a floor and a few casters. A cost that scales with depth
  complexity needs the showcase on the RTX.

## 4. Not done, and why

* **The RTX** (milestone 314's two decisions): not timed — the owner's call this morning.
* **The local maps as the default**: 2.5-3 ms more than the atlas in the osteria; the sized lights' lookup and the
  maps' shadow passes first.
* **The atlas left undrawn for lights the maps serve**: needs the coarse pages always resident (no fallback) and the
  volumetric fog and the gas reading the maps; worth it with many local lights, little in the osteria (0.2 ms).

## 5. Next

1. On the RTX when it may be used: milestone 314's two decisions in the osteria (the opaque pass, the render thread).
2. The local maps' shadow passes: the people's pages made again every frame (246 a frame in the osteria).
3. Areas not worked on since m293: GI's thin geometry and small rooms (Lumen's surface cache sees them), characters'
   hair as strands by default, vegetation near the camera.

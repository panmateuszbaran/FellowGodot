# FellowEngine — milestone 385 report (the terrain's grass blades on Mobile)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0542. The cloud container; no GPU.

## What

A terrain's foliage kind with a `strand_range` (decision 0422) is drawn near the camera as tufts of grass blades. The
strand rasterizer draws them, and the kind's meshes are hidden within that range by their per-instance ranges.

Both halves now work on Mobile: the strand rasterizer since milestone 382, the instance ranges since milestone 384. The
terrain still asked for Forward+ by name. It now asks whether the renderer applies the instance ranges:
* **Mobile** draws the blades. The meshes switch on at the middle of the band where the blades thin out, since Mobile
  has no dithered fades.
* **Forward+ with MultiMesh culling off** draws the meshes. Before, it drew the blades with every mesh over them.
* **Compatibility** draws the meshes, as before, and now gives a configuration warning, as Forward+ without culling
  does.

## Checks

On lavapipe.

| a grass scene, Mobile against Forward+ | levels, mean | pixels more than 16 levels off |
|---|---:|---:|
| before (the meshes, no blades) | 2.695 | 22 280 |
| after | **0.650** | **451** |

The scene: 0.3 m boxes standing for grass, blades within 12 m, the boxes on to 30 m.

* **The suite.**
  * A new scene, `blades`, for Forward+ and Mobile; each draws the same picture on a second run.
  * Mobile against Forward+: 2.07 levels. That is mostly the bare ground, which stock's two renderers shade
    differently.
  * The whole suite passes: 95 scenes, 93 identical, the two `gi_cover` pictures 1 level off in 0.08 % and 0.7 % of
    their pixels, within their known tolerance; 24 minutes.
* **The warning** is given on Compatibility and not on Mobile (`fellow_agent.py check`).

## Next

* Dithered fades on Mobile (decisions 0256 and 0257): the impostors' and the blades' bands, and the HLOD's members.
* Volumetric fog on Mobile: the largest gap left in milestone 383's survey.

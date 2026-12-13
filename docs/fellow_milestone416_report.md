# FellowEngine — milestone 416 report (Compatibility's volumetric fog lit by the light grid)

Status: **FINAL** (2026-12-13). Branch `fellow/geometry`. Decision 0573. The cloud container; no GPU.

## What

Milestone 414's light grid draws every omni and spot light in view on Compatibility's surfaces, but the volumetric fog
(milestones 411 and 413) still read only the light blocks' 32 nearest of each kind. In a foggy street of a hundred
lamps the far lamps lit the road and not the fog.

With the grid on, the fog's density pass now reads it as the scene shader does: each froxel's sample finds its screen
tile and depth bin and adds the lights of the tile's mask within the bin's range, with the same terms as before (range,
cone, projector, phase, fog energy). The blocks' lights that are in the grid are marked and left out of the pass's own
loops; shadowed lights keep their passes over the fog's atlas.

## Measurements

The suite's new `many_lights_fog` (160 lights in fog), Compatibility with every option against Forward+'s golden on
lavapipe:

| | mean levels | pixels over 16 |
|---|---:|---:|
| without the grid | 66.056 | 143 949 |
| the grid, the fog from the blocks (milestone 415) | 0.593 | 756 |
| **the grid, the fog from the grid** | **0.437** | **0** |

The difference is the far lamps' glow in the fog. The suite's other Compatibility pictures are unchanged.

**Cost:** not measured, no GPU. The density pass evaluates a froxel's lights from the grid instead of the blocks' 64.

**The suite:** 201 scenes (3 new: `many_lights_fog` in `base`, `compatibility_all` and `compatibility_grid`), 200
identical to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); the release
template's pictures identical to the editor build's; no errors; 82 minutes.

## Next

* **Area lights** in the light grid and the fog.
* **Defaults (the owner's call):** whether the Compatibility options should be on by default.

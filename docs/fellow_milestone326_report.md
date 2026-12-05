# FellowEngine — milestone 326 report (where the local maps' 2 ms go)

Status: **FINAL** (2026-12-05). Branch `fellow/geometry`. Decision 0478 (rejected, reverted). The GPU paused after this
milestone's jobs (the owner).

Milestone 323 left the local virtual maps (decision 0459's option, off) 2.0 ms a frame over the shadow atlas in the
osteria at 1080p.

## Where they go (job m326a, pass timestamps, two runs each)

| pass | through the atlas | through the local maps | difference |
|---|---|---|---|
| the whole frame between the markers | 11.75 ms | 13.80 | **+2.05** |
| the opaque pass (the chandelier's sized light's lookup) | 3.58 | 4.64 | **+1.07** |
| the shadows (the maps' pages drawn, in parallel with the GI) | 1.28 | 2.00 | +0.72 |
| marking the maps' pages | — | 0.20 | +0.20 |
| the transparent pass (its lookup) | 0.42 | 0.57 | +0.15 |

The atlas's omni shadow pass (0.23 ms) stays in both: the fire's light, which moves every frame, is left to the atlas
(decision 0463).

## Tried: decision 0478 (rejected)

The soft filter's 16 blocker-search and 8 filter taps each read the map's page table before their texel. Reading the
page under the receiver once for every tap in it (the same pixels on lavapipe, the suite 71 of 71) gave on the RTX
(job m326b) 11.19 → 11.16 ms through the maps and 4.64 → 4.59 ms in the opaque pass; the blocker search halved (a
diagnostic, experiment 26) 4.50-4.62 ms. Neither is the lookup's cost; reverted, the engine's code as milestone 325's.

## Next

1. Experiment 23 again (the lookup compiled, never run) to tell the lookup's work from its code's weight on the colour
   shader, when the GPU may be used.
2. The maps' pages drawn (+0.72 ms: the room's people, dynamic casters, drawn into 25 passes a frame).
3. A sun's light function in the Mobile renderer; areas not worked on since m293 (GI's thin geometry, hair as strands
   by default, vegetation near the camera).

# FellowEngine — milestone 388 report (volumetric fog on Mobile)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0545 (an option, off). The cloud container; no GPU.

## What

Stock Godot draws the environment's volumetric fog on Forward+ only. Milestone 383's survey put three of Mobile's
widest gaps down to it: `sun_shafts`, `materials` and `ies_fog`. The new option
`rendering/fellow/post/volumetric_fog/mobile` (off, read at start-up) brings it to Mobile:
* **The update.** Forward+'s froxel update now also runs without light clusters or GI: every froxel reads one empty
  cluster. Mobile runs it after its shadows. The directional lights with their shadows (a sun's light function too),
  the sky and the FogVolumes light the fog. Positional lights do not yet.
* **The scene shader** reads the volume at a new binding and blends it with the depth fog as Forward+ does.
* **The sky.** Stock's sky draws the fog over the sky, and over a coloured background through its fog-only pass. Mobile
  now draws that pass when there is volumetric fog, as Forward+ does.

Without the option nothing is made or read: the fog's shaders are not even compiled.

## Checks

On lavapipe, against Forward+'s goldens:

| scene on Mobile | without | with the option |
|---|---|---|
| `sun_shafts` (a canopy's light function in the fog) | 25.195 levels, 81 737 px | **1.116 levels, 0 px** |
| `materials` (the haze over the sky and the scene) | 13.149 levels, 56 933 px | **0.863 levels, 2 277 px** |
| `ies_fog` (two IES spot lights in fog) | 9.025 levels, 23 416 px | 7.607 levels, 19 175 px |

"px" counts the pixels more than 16 levels off.
* In `materials`, what is left is stock Forward+'s SSR, SSAO, SSIL and glow.
* In `ies_fog`, the lights' cones are missing.

* **The suite.**
  * A new group, `mobile_fog`, holds the three scenes with the option on; each draws the same picture again.
  * The whole suite passes: 100 scenes, 99 identical, `base/gi_cover` 1 level off in 0.08 % of its pixels, within its
    known tolerance; 27 minutes.
* **The cost is not measured** (no GPU). The compute passes are Forward+'s, at the project's froxel size.

## Next

* Positional lights in Mobile's fog: a loop over the frame's omni and spot lights for each froxel, since Mobile has no
  clusters.
* Dithered hand-overs on Mobile and Compatibility.

# FellowEngine — milestone 451 report (the people's materials baked into an export)

Status: **FINAL** (2026-12-17). Branch `fellow/geometry`. Decision 0609. The cloud container; no GPU.

## What

A player's first start compiles every shader that the export's shader cache lacks. Godot's shader baker fills that
cache with the shaders of the export's resources. The showcase's people wear materials made at run time from their
imported meshes', with skin, hair and cloth features added, so no resource holds them. Milestone 343 put them at about
65 % of the exported showcase's 20-40 s first frame on the RTX.

**The change (decision 0609):**

* The shader baker asks each exported node's script for a static `_fellow_bake_materials()`, and bakes the materials it
  returns.
* The showcase's crowd returns the people's materials. `FellowPerson.bake_materials()` dresses each person once.
* `FellowPerson` is now a `@tool` script. In the editor, a script that is not one keeps its static variables
  uninitialised, and the materials came out without most of their features.
* The baker holds its queued variant sources as UTF-8. With Strings, the export with the hook was killed at 6.2 GB of
  the container's 7.

## Measurements

A copy of the showcase that dresses the cast as the crowd does, exported with the baker, each run from an empty shader
cache on lavapipe:

| | scene shader groups baked | variants compiled, first 30 frames | 30th frame |
|---|---:|---:|---:|
| without the hook | 57 | 150 (37.3 s) | 120.3 s |
| the hook, `FellowPerson` not a tool | 63 | 120 (32.2 s) | 126.5 s |
| **the hook** | **72** | **0** | **107.6 s** |

**Found:** the baked shaders are keyed by the engine's commit. A template built one commit before the editor loaded none
of them, the engine's own included. An export gains from the baker only with a template from the editor's commit.

**Not measured:** the RTX's first start, the seconds the player waits.

## Next

* On the RTX when the GPU is free again: the exported showcase's first start with the people baked, against milestone
  343's 24-42 s first frame.
* The eyes close up, whose cornea the showcase cuts away.

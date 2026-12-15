# FellowEngine — milestone 430 report (Compatibility's transparent pass blended in linear light)

Status: **FINAL** (2026-12-15). Branch `fellow/geometry`. Decision 0588. The cloud container; no GPU.

## What

Milestone 429 left the grass blades on Compatibility 1.37 levels from Forward+. Black blades showed why: the ground
under them darkened about twice as much as on Forward+, with the same coverage. Compatibility blends each transparent
draw's colour after the colour has been tone mapped and encoded to sRGB, into a picture that is encoded too. In sRGB, a
dark, thin draw darkens the background about 2.2 times as much as it does in light, and a light draw brightens it less.
Every transparent material has this error. Forward+ and Mobile blend in linear light.

**The change (decision 0588):** `rendering/fellow/shading/compatibility_linear_blending`, off by default.
* Before the transparent pass, the picture is decoded and its tone mapping undone into a half-float target. The inverse
  tone mappers are the HDR screen texture's (milestone 420), now shared.
* The pass draws into that target, each draw writing its light before tone mapping. Mix, add and multiply all work in
  linear light, as on Forward+.
* A full-screen pass tone maps and encodes the target back into the picture where a draw changed it. Elsewhere the
  picture keeps its own pixel exactly.

Frames without transparent draws are untouched.

## Measurements

Every base scene, every other Compatibility option, levels from Forward+:

| scene | before | **after** |
|---|---:|---:|
| `rain` | 1.14 | **0.28** |
| `blades` | 1.37 | **1.02** |
| `destruction` | 0.40 | **0.34** |
| `materials` | 1.23 | **1.18** |

* 4 scenes moved closer and none further. 54 of the 60 are identical with the option on or off.
* `refraction` and `water` move by at most 1 level where their transparent surfaces are.
* The mean without the GI scenes went from 0.672 to 0.649.
* The rain's streaks are as bright as Forward+'s. Under the black blades, the ground now darkens 13-22 % more than on
  Forward+, against 60-115 % more before.

**Cost:** not measured, no GPU. In a frame with transparent draws it adds two half-float targets (16 bytes a pixel) and
two full-screen passes.

**The suite:** 278 of 279 scenes (5 new: the `compatibility_linear_blending` group) identical to their goldens and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the HDR screen
texture's groups too (its inverse tone mappers moved into the shared include); the release template's pictures identical
to the editor build's (`gi_cover` the same 1 level); no errors; 89 minutes.

## Next

* **FellowHair3D's ribbons on Compatibility** (`hair_strands`, 1.26). The ribbons' pixel size reads the projection's y
  scale, which is negative on Compatibility, so the ribbons are drawn at their true sub-pixel width. With this milestone
  their coverage could be blended in light, as the blades' is.
* **The blades' hand-over band** on Compatibility.
* **FellowGasVolume3D on Compatibility** (`fire`, 1.9).

# FellowEngine — milestone 418 report (the rainbow on Compatibility, and over surfaces everywhere)

Status: **FINAL** (2026-12-13). Branch `fellow/geometry`. Decisions 0575 and 0576. The cloud container; no GPU.

## What

After milestone 417 the suite's `rain` scene was still 5.0 levels from Forward+ on Compatibility with every option:
FellowRain3D's rainbow (decision 0134) was missing there.

**Decision 0575: the bows on Compatibility.** Compatibility has no linear colour buffer to add them to after the
opaque pass, so they are added where its fog is, inside the draws, before tone mapping:
* the opaque draws' base pass adds the bow at the pixel's angle from the point opposite the sun, times the rain between
  the camera and the surface (half at 150 m);
* the sky adds it with all the rain.

The table, the light and the formula are the other renderers'. The table's code moved to
`servers/rendering/fellow_rainbow_table.cpp` so that both renderers build it. With decision 0161's stable bits the
draws keep the bow's code once a rain node can show one, with no light while there is no bow, so that the materials
do not compile again as the sun comes out.

**Decision 0576: Forward+ and Mobile drew no bow over surfaces.** Compatibility's picture showed both bows, faint, over
the wet ground; Forward+'s did not. Their pass reconstructed the pixel's position from the depth buffer's 0-1 with a
matrix that takes -1-1, as every other FellowEngine effect and stock's motion vectors feed it. Every surface came out
within 0.1 m of the camera, with almost no rain in front of it. The line is as old as the file's history. Corrected,
a surface gets the bow decision 0134 describes: half of it at 150 m.

## Measurements

The `rain` scene (lavapipe), Compatibility against Forward+'s corrected picture:

| Compatibility's options | without the bow | **with it** |
|---|---:|---:|
| none | 40.8 | **37.0** |
| `compatibility_linear` | 15.2 | **11.3** |
| `compatibility_multiscatter` | 7.8 | **3.5** |
| every option, linear sky | 5.1 | **1.17** |

With every option the pixels more than 16 levels off go from 13 950 to 3 703, nearly all of them on the drops.

Forward+'s `rain` against its previous golden: 0.24 levels, 85 pixels over 16 (22 at most), the faint bows over the
ground. Mobile follows it (1.15 levels, none over 8). The suite's other scenes with a rain node have no bow and are
unchanged, on Compatibility too with the bow's code kept.

**Cost:** not measured, no GPU. On Compatibility an arc cosine per opaque pixel while a rain node with a rainbow is in
the scene, a table sample inside the bows.

**The suite:** 214 of 216 scenes (1 new: `rain` in `compatibility_linear_sky`; `rain` re-blessed in `base`,
`render_thread`, `mobile` and the four Compatibility groups that had it) identical to their goldens and `gi_cover` 1
level off in 0.08-0.1 % of its pixels in `base` and `sdfgi_gather` (SDFGI's known variation; in `sdfgi_gather` the
release template's too, 0.02 %); the release template's other pictures identical to the editor build's; no errors; 81
minutes.

## Next

* **GI on Compatibility**, the widest gap left (17-37 levels).
* **The radiance cubemap's filtering** on Compatibility.
* **The README's Bistro rainbows** were taken with decision 0576's bug: on the RTX, a look at the bows over the street's
  facades.
* **Defaults (the owner's call):** whether the Compatibility options should be on by default.

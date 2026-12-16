# FellowEngine — milestone 445 report (Compatibility's reflection probes as Forward+'s)

Status: **FINAL** (2026-12-16). Branch `fellow/geometry`. Decision 0603. The cloud container; no GPU.

## What

Milestone 444 found that Compatibility's sky radiance levels were filtered for another roughness than the scene reads
them at. Its reflection probes have a larger mismatch of their own:

| | levels (a 256 probe) | level *i* filtered for | roughness *r* read at |
|---|---|---|---|
| Forward+ | 8 | (*i* / 7)² | √*r* × 7 |
| Compatibility, stock | 7 | (*i* / 6)² | *r* × 7 |

Read at the roughness itself, roughness 0.25 came from a level filtered for about 0.085: a probe's reflections were far
sharper than on Forward+.

**The change (decision 0603):** with `rendering/fellow/shading/compatibility_linear_probes`, a probe's levels are made
and read as Forward+'s: one more level, each filtered for the roughness the scene reads it at with Forward+'s samples
(decision 0602's), read at the square root of the roughness.

## Measurements

Compatibility with every option, levels from Forward+ (pixels more than 16 levels off; the worst pixel):

| scene | before | **after** |
|---|---:|---:|
| `probe_room` | 0.41 (490; 112) | **0.34** (58; 85) |
| `lights` | 0.10 (195; 241) | 0.15 (166; **104**) |

* Only these two of the 61 base scenes have a probe; the other 59 are unchanged, and Compatibility's mean outside GI
  stays at 0.409.
* In `lights` the chrome sphere comes closer. Its rough floor reads the probe's last level, 2 × 2 texels on both
  renderers, and comes out 0.3 levels too bright on average.

* **The suite's groups with the option:** 13 of their 119 pictures changed, all `probe_room` (closer to Forward+ in each
  group) and `lights` (its worst pixel 241 → 100-104 levels off where the light grid is on). They were re-blessed.

**The suite:** 318 of 319 scenes identical to their goldens (13 pictures of the Compatibility groups re-blessed) and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation, in its release picture of `sdfgi_gather` too);
the release template's other pictures identical to the editor build's; no errors; 115 minutes, near the two hours one
run is allowed: the next suites run in two parts.

## Next

The renderer parity series (milestones 435-445) has brought Mobile to 0.015 levels from Forward+ and Compatibility to
0.41, outside GI. What is left there is mostly GI, which neither renderer has. The owner asked where FellowEngine stands
against AAA: a new assessment is next.

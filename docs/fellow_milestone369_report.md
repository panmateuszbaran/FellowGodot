# FellowEngine — milestone 369 report (FellowEngine's scenes on Mobile and Compatibility)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0526 (tools). The cloud container; no GPU.

## What

Milestone 367 found a Mobile error only by playing whole games on that renderer. The regression suite checks
FellowEngine's 43 feature scenes on Forward+ only. `regression.py renderers` now draws them on Mobile and
Compatibility as well:
* it fails on their engine errors, except a renderer's own limits listed in `suite.json`;
* it writes a sheet putting each scene's Forward+ golden beside the other renderers' pictures.

It has no goldens, since the renderers draw differently. `AGENTS.md` names it for changes that reach those renderers.

## Found

| renderer | errors | pictures |
|---|---|---|
| Mobile (full precision) | none in 43 scenes | as Forward+'s, but for the features that are Forward+'s alone (each with its warning): gas not drawn, no wet surfaces, darker without SDFGI |
| Compatibility | one, stock's: dual-paraboloid omni shadows unsupported (`pos_cache`; now listed as known) | brighter and bluish (stock's difference, decision 0524); no gas, flat water |
| Mobile, half precision (lavapipe) | none | **19 of 43 scenes lose the sun** (21-48 levels darker), as decision 0524 found in one scene |

## Next

On the RTX: Mobile's half precision, to tell whether the sun goes missing on a GPU as on lavapipe.

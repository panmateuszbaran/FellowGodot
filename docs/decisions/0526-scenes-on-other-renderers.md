# 0526 — FellowEngine's scenes on Mobile and Compatibility

Status: **KEEP** (tools) · Branch `fellow/geometry` · Code: `tools/fellow_regression/regression.py` (`renderers`),
`suite.json` (`renderer_known_errors`) · Check: the command itself on the 43 base scenes

## Problem

The regression suite renders FellowEngine's features on Forward+ (and, since decisions 0521-0522, one meadow on each
other renderer). Milestone 367 found a Mobile error (a buffer written inside a draw list) only by playing whole games
on it: a change to shared shaders, or to a node's state the renderers share, had no check on the renderers a phone or a
web page uses.

## Change

`regression.py renderers` renders the base group's 43 scenes with each other renderer (chosen in a copy of the
project's settings). It fails on any engine error, except a renderer's own limits that `suite.json` lists for a scene
(`renderer_known_errors`: reported and counted). It writes `renderers_sheet.png` with each scene's Forward+ golden beside
the other renderers' pictures. It has no goldens: the renderers are meant to draw differently, and the sheet is for
looking. Mobile runs in full precision unless `--half-precision` is given (decision 0524). The sheet is written with
Pillow where it exists and with the standard library's zlib otherwise.

## Measurements

The 43 scenes (milestone 368's build), lavapipe and llvmpipe:

* **Mobile (full precision)**: no engine error in any scene. The pictures match Forward+'s except where a feature is
  Forward+'s alone, each with its node's warning: the gas and fire are simulated but not drawn; wet and snowy surfaces,
  puddles and the rainbow are missing; SDFGI's scenes (`gi_cover`, `sun_gi`, `ies_gi`) are darker; `screen_light` has
  no bounce.
* **Compatibility**: one error, in `pos_cache`: "Dual paraboloid shadow mode not supported in the Compatibility
  renderer", stock's, 106 times (now listed as known). Otherwise the documented limits: no gas, a flat water surface,
  no wet surfaces. Every scene is brighter, with a bluish ambient (decision 0524: stock's renderers differ).
* **Mobile in half precision** (lavapipe): 19 of the 43 scenes lose the sun. In the materials, climb, weathering and
  vehicle scenes the mean brightness drops by 21-48 levels, with 35-70 % of pixels changed against full precision;
  24 scenes are unchanged. It is decision 0524's finding, at the suite's scale.
* The command on `lights`, `pos_cache` and `meadow`, both renderers: no failure, 106 known errors counted, the sheet
  looked at.
* **Where the sun goes** (decision 0524's minimal scene, Mobile in half precision, probes added to the scene shader in a
  build not kept): the directional loop runs; the light is not in shadow; the normal is a unit vector facing the
  light; the light's colour passed is non-zero. Yet `light_compute()` leaves `diffuse_light` as it was. The same Burley
  diffuse computed inline from the same inputs, beside the call, is non-zero. Identical arithmetic gives two answers,
  and turning off unrelated code (the ambient light, the specular lobe) brings the sun back. That points to a miscompile
  of the half-precision function by lavapipe (Mesa 25.2.8, LLVM 20) rather than to the shader's arithmetic. The RTX's
  Mobile renderer will tell.

## Decision

KEEP: a check to run when a change reaches Mobile or Compatibility (`AGENTS.md`).

## Not done

* Goldens per renderer: lavapipe is deterministic, so Mobile's and Compatibility's pictures could be exact checks too.
  They would double the suite's time; the sweep stays a look and an error check.
* Mobile's half precision on a GPU (the RTX): the probes point at lavapipe, a GPU confirms it.

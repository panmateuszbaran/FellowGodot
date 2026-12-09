# 0527 — A game's play steps on several renderers

Status: **KEEP** (tools) · Branch `fellow/geometry` · Code: `tools/fellow_agent/fellow_live.py` (`play --renderers`,
`--mobile-full-precision`), `fellow_agent.py` (`contact_sheet()`), `selftest.py` · Check: the selftest, the racing
example

## Problem

Milestone 367 checked the kit's games on Mobile and Compatibility by hand: a shell loop over renderers, one `play` per
renderer, a script to put the screenshots side by side, and an `override.cfg` written and removed for Mobile's full
precision on lavapipe. An agent making a game for the web or for phones would need the same steps every time.

## Change

`fellow_agent.py play --renderers forward_plus,mobile,gl_compatibility` plays the same steps once with each renderer
(Compatibility on OpenGL) into `<out>/<renderer>/`. It writes `renderers_sheet.png`, one row per screenshot and one
column per renderer, and one report: each renderer's problems and failed steps. It fails if any renderer fails.
`--mobile-full-precision` writes a temporary `override.cfg` for the Mobile run (refusing a project that has its own),
for lavapipe (decision 0524). The sheet is drawn with Pillow where it exists and with the standard library otherwise.
`AGENTS.project.md` already sends web and phone games to the other renderers (decision 0524); `--renderers` does it in
one command.

## Measurements

* The racing example, three renderers at 640 × 360 with Mobile in full precision: every step passes on each in 115 s
  in all, and the sheet shows the title, the rivals, the driving and the finish side by side (Compatibility brighter,
  as decision 0524 measured). The project was left without an `override.cfg`.
* The selftest: a new check plays the counter scene on Forward+ and Compatibility (draft, 320 × 180): both pass and
  the sheet is written. 65 of 65.

## Decision

KEEP.

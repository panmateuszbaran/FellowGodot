# FellowEngine — milestone 370 report (a game's play steps on several renderers)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0527 (tools). The cloud container; no GPU.

## What

`fellow_agent.py play --renderers forward_plus,mobile,gl_compatibility` plays one list of steps once with each
renderer. It writes one report and `renderers_sheet.png`: each screenshot in a row, each renderer in a column.
`--mobile-full-precision` adds a temporary `override.cfg` for the Mobile run on lavapipe, whose half precision loses
the sun (decision 0524). Milestone 367's manual loop over renderers becomes one command for an agent making a game for
the web or for phones.

Milestone 368's trampling on Compatibility also got its soak: three minutes of eight trampling balls, 14 392 stamps.
There were no errors, and objects and video memory stayed flat.

## Checks

* The racing example plays on the three renderers in 115 s. The sheet was looked at, and no `override.cfg` was left
  behind.
* The selftest passes 65 of 65, including a new check: a play on Forward+ and Compatibility with its sheet.

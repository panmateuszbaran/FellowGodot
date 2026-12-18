# FellowEngine — milestone 462 report (the showcase's player mantling, filmed on the RTX)

Status: **FINAL** (2026-12-18). Branch `fellow/geometry`. No decision (a tool and a film). The RTX 5070 Ti laptop (job
m462a, milestone 460's editor build: no engine change since).

## What

Milestone 461 filmed the mantles of milestones 458-459 with the mannequin on lavapipe. This films them in the showcase
itself: the rooftops' player, dressed as a person, with its own controller.

`showcase/tools/climb_look.gd --program=mantles`: on the square, a wall of each height in `--mantle_heights` (1.1,
1.85 and 2.3 m by default) is put up in turn, 3 m ahead of the player, who runs at it without sprinting, mantles onto
it and a second later is put back for the next. The camera watches from the side. `--mantle_windows=0` takes the
clips' contact markers off, which plays the mantles as before milestone 458.

## On the RTX

Job m462a ran it twice at 1280 × 720, every frame, about 25 seconds each. All three walls were mantled both ways.
Side by side (`docs/showcase/mantles_rtx_m462.jpg`, a moment of the 2.3 m wall): without the windows the player is on
top while, with them, it is still pulling up from the edge it gripped. The mantle onto 2.3 m takes 0.15 s longer
(decision 0617).

No engine code changed, so the regression suite was not run.

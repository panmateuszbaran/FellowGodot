# FellowEngine — milestone 341 report (the first bounce indoors, four ways tried)

Status: **FINAL** (2026-12-07). Branch `fellow/geometry`. Decision 0498 (rejected). lavapipe in the cloud container (2
vCPUs), no GPU.

Milestone 340 found GI Rooms' rooms' first bounce short of the path tracer's once the shell's leak is gone (a 40 cm
shell): the room lit only through a doorway −1.03 stops, the lit room −0.30. Four ways were tried against it, on the
first bounce alone and on sixteen bounces:

| | the doorway room (first bounce) | GI Rooms' error (sixteen bounces) |
|---|---|---|
| decision 0497 | −1.03 | 0.43 |
| the direct light's shadow softness | −1.03 (the same pictures) | |
| rays passing edges | −1.03 | 0.43 |
| a hit's light among the surface cells | −0.96 | 0.45 |
| rays at shallow angles going on | −0.97 | 0.47 |

None kept (decision 0498). A smaller field surface bias (an existing setting) brightens the doorway room, through its
10 cm partition: the corridor's leak grows with it.

Two existing settings on the first bounce: denser screen probes (tile 8, 32 rays) the doorway room −1.03 → −0.90; no
screen trace −0.81, and the corridor's first bounce +1.22 → −0.82 — decision 0434's screen trace moves it by two stops.

## Next

1. The corridor's first bounce with and without the screen trace (+1.22, −0.82 against the path tracer): what the
   on-screen hits read there; then the sun's patch as SDFGI's cells hold it.
2. On the RTX (when there is a GPU again): decision 0497's cost and the showcase's osteria with it.

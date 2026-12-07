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

## Next

1. The sun's patch as SDFGI's cells hold it, against the path tracer's floor (SDFGI's debug view), and the screen probes'
   density round the doorway.
2. On the RTX (when there is a GPU again): decision 0497's cost and the showcase's osteria with it.

# FellowEngine — milestone 284 report (the strands indoors)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0424. Run on lavapipe alone (no GPU).

* The strands' (hair's and grass's) ambient light was the environment's everywhere; indoors every other surface takes
  SDFGI's. Now the strands read SDFGI's probes where its cascades reach — trilinear, towards the normal, their
  occlusion, blended between cascades and into the environment at the last — as the scene shader's forward GI lights a
  transparent surface (gap analysis m283's next item).
* `hair_check.gd --room=1` (a room with warm walls, SDFGI on): the strands within 1-4 levels of the ribbons in every
  view, the shaded side as warm as theirs. Figure `docs/showcase/hair_strands_sdfgi_m284.jpg`.
* The regression suite: 49 of 49 exact.

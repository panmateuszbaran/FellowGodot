# FellowEngine — milestone 461 report (the mantles filmed)

Status: **FINAL** (2026-12-18). Branch `fellow/geometry`. No decision (a tool). The cloud container (lavapipe).

## What

Milestones 457-459 warped the rooftops' mantles to the hands' contact with the edge and slowed the jump onto a high
ledge. Their checks measured it and photographed the contact; this films it, so the motion itself can be seen.

`showcase/tools/mantle_contact_check.gd --film=<dir>` films each lane's mantle from the side, every frame from its
start to a third of a second after its end (`<dir>/<height>/f%04d.png`), with the pose's own blends off so the clip is
seen from its first frame. Run with `--windows=0` (one scale over the whole clip, as before milestone 458) and without,
on ledges of 1.5, 1.85 and 2.3 m, the two films side by side show the difference
(`docs/showcase/mantles_film_m461.jpg`, a frame half a second in): before, the body is still far from the wall when the
clip grips; after, the hands are on the edge and the body at the wall.

The check's numbers are unchanged by the option; no engine code changed, so the regression suite was not run.

## Next

* The vault's planted hand, with a window of its own.

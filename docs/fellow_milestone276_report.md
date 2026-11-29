# FellowEngine — milestone 276 report (the prediction's maps moved, not copied)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0416.

* The virtual shadow map's per-frame hash maps (decision 0412's casters seen and since when, decision 0396's dynamic
  casters' boxes) reserved for last frame's count and moved into the map's state instead of copied each frame.
* RTX, the map's CPU update against the binary before: 30-50 µs less in one round, the same in the other — under the
  runs' spread; lavapipe's view turned back to the same pixels.
* The regression suite 48/48 exact.

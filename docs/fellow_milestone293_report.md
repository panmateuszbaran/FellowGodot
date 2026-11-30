# FellowEngine — milestone 293 report (the osteria's arches; the rain view's lost GPU narrowed)

Status: **FINAL** (2026-11-30). Branch `fellow/geometry`. Decisions 0435, 0436. The RTX 5070 Ti laptop at 1080p (jobs
m293c-t) and the cloud.

* **The osteria's thin dark arches** (decision 0435; figure `docs/showcase/osteria_arches_m293.jpg`). Seen since
  milestone 290 on the left and back walls, by day and at night, and not light: they stayed with every omni light's
  shadow a cube's, without SDFGI and without the screen gather (job m293c), and with the plaster shader's fallen
  patches off (m293d, reverted). They were CasaRosa's own ground-floor openings — arched windows on its side facades
  and the back, a back door — whose glass and door stand 0.1 m inside the room's walls: their reveals' intrados came
  through the plaster. The copy of the building's mesh the osteria opens its front in now has every vertex inside the
  room moved to just behind the nearest wall (`_behind_walls()`, 10 ms once). Gone from all three walls; from the door
  and on the square the frames are the same.
* **The brazier's rain view's lost GPU** (milestone 290; decision 0436, open). The Windows System log has, at the minute
  of each lost run, NVIDIA's Xid 13 — `Graphics Exception: SKEDCHECK36_DEPENDENCE_COUNTER_UNDERFLOW failed` — and a
  reset: an exception in the graphics engine, not a timeout. Every lost run had the osteria's chandelier light sized
  (soft omni shadows: the showcase between two commits of milestone 290); none of 54 since it is a point (the very build
  that lost it included). Sized again with the current build: 15 of 40 runs lost or hung. Any one of five FellowEngine
  features on the light's path off (the persistent instance data, the positional shadow cache, its max-mip, the batched
  taps, the stable scene bits), of the rain's parts (the ground's wetness, the splashes, the drops), the clouds or the
  osteria fire's smoke: still lost, 15 of 53 together. FellowEngine's renderer off: none of 14; the gas volumes'
  rendering off: none of 6 (and none of 7 with all the fluids' rendering off); the brazier's smoke hidden alone: none of
  12; the weather clear instead of the storm: none of 14. So: a soft-shadowed omni light in the frame (out of view,
  behind the osteria's walls) and the brazier's smoke drawn as the storm makes it. The showcase's lights are points, so
  the showcase itself is safe; the cause is the next thing to find, with the validation layer on the RTX (in the cloud
  it runs the showcase out of memory).
* `benchmarks/tools/repeat_runs.py` (new): a command run many times, arms interleaved, each run under a timeout,
  sorted into ok, lost, hung. `climb_look.gd --rain_set=<property>:<value>,...` sets the rain node's properties.
* The gap analysis after the night: `docs/fellow_gap_analysis_m293.md`.

## Checks

* The showcase's osteria inside at night and by day, from its door, the square by day (job m293e) on the RTX.
* No engine change: the regression suite as after milestone 292 (49 of 49 exact).

## Next

1. Decision 0436's cause (the validation layer on the RTX; NVIDIA's Aftermath).
2. Thin cloth as partial cover in SDFGI (decision 0434).

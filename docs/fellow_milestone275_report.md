# FellowEngine — milestone 275 report (two looks before the morning)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. No decision (no change to the engine).

* **The stone's white flecks under the moon** (milestone 269's open point): the osteria's door at night on the RTX with
  the moon's specular share 1, 0.5 and 0 (`--night_set=spec:<v>`, new) and with the screen-space roughness limiter off:
  the flecks stay with no specular at all (the frame 1.22 levels on average from the default, the flecks unchanged)
  and the limiter makes no difference (0.15). They are diffuse: the normal-mapped relief's tops turned to the low moon,
  lit as they would be; micro-shadows (milestone 272) darken the joints between them, not them. What would soften
  them is the art (the stone's normal strength at night, more of the night sky's fill), not the shading.
* **`fellow_agent.py check` over the showcase** with the night's last build: its 43 scripts load and run without
  errors (the crowd's of milestone 271 among them); two scenes fail as before — they need a RenderingDevice (the check
  runs without one) and the motion model's weights (not in the repository).
* **A longer play of the night's end** (the engine's code at the night's end, the showcase as it is now): the weather
  program for ten minutes (36 000 frames: the wall clock's frame 12.27 ms on average, 13.84 ms at the 95th percentile)
  and the night for five (11.10 ms, 12.59 ms): no errors in either log.
* **The people close up under the low sun with micro-shadows** (milestone 272): the person the same; the setts round
  them darker in their gaps, the ground's relief stronger (4.7 levels on average over the frame) — the strongest the
  setting changes the showcase; off it is as before.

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

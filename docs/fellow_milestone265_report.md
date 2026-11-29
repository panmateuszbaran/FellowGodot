# FellowEngine — milestone 265 report (gas no view sees stepped less often)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0407.

Milestones 263-264 trimmed the sun's shadow map; the next large cost of the showcase's frame on the RTX was its gas
volumes — and the viewport's GPU time does not show it (the steps run before the view's passes). Profiled with every
volume awake, then each asleep in turn (`climb_look.gd --gas_set`, the volumes awake listed): the osteria's fire, inside
its room, cost 0.7-1.0 ms of the square's and the hay cart's frames — unseen there, within its 45 m `sleep_distance`,
and in the frustum (`sleep_offscreen` cannot tell walls from air). Asleep, its light would stop flickering through the
door.

* **The views' rays read back per volume**: the gas trace pass sets a volume's bit when a ray reaches it in front of the
  scene's depth; each volume keeps when it was last seen.
* **`FellowGasVolume3D.unseen_step_interval`** (1 by default): unseen for a quarter of a second, a volume is stepped one
  physics tick in that many, by the ticks' time — its flames' light still flickering, its sound and its burning
  objects going. The showcase's fire and brazier 3, its chimneys 4.
* RTX: the gas steps' timestamps 2.2-2.9 → 1.4-2.1 ms on the square, at the hay cart, in its orbit and at the osteria;
  the wall clock's frame (now printed by `climb_look.gd`) over three rounds: the square 13.2-13.7 → 12.1-12.9 ms, the
  hay cart 13.2-14.0 → 12.5-13.3 ms, the orbit 14.3-15.6 → 14.3-15.0 ms, inside the osteria 11.0-11.9 → 11.2-11.5 ms
  (the laptop's GPU drifts between runs by as much as a pair's difference).
* The regression suite 48/48 exact (its fire stepped every tick).

Also measured: the brazier, seen from both outdoor views, costs about 1 ms of its own; the chimneys in view 0.4-0.6 ms.

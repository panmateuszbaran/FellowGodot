# FellowEngine — milestone 269 report (two trials, and the night's work measured at once)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decisions 0410 (its Rejected section), 0411 (REJECT).

* **Every other blocker-search tap** under a temporal filter (`debug/vsm_soft_variant` 8, kept as a diagnostic): the
  opaque pass 0.08-0.16 ms less, but the penumbrae grainier — four times the pixels differing from every tap's at the
  hay cart that half the filter's taps (decision 0410) differ by. Rejected.
* **The clouds' fine steps twice as long deep in a cloud** (T < 0.25): the clouds' pass 1.26-1.31 → 1.26-1.27 ms, the
  same; rejected and taken out (decision 0411). The clouds cost 1.21-1.29 ms on the square, 0.35-0.40 ms without the
  realism, 0.18-0.20 ms without the detail.
* **The night's work at once**: milestone 262's binary against this one, the same showcase (its gas with two V-cycles
  for the old one, as it had), three rounds alternating — the wall clock's frame on the square by day 12.84-13.86 →
  11.66-12.58 ms, at the hay cart 13.21-14.07 → 12.29-13.03 ms, in its orbit 15.69-15.94 → 14.25-14.47 ms, inside the
  osteria 11.88-11.92 → 10.98-11.15 ms, in the demo 12.30-12.70 → 10.36-11.46 ms: 7-10 % off every view.
* **Larger virtual shadow map pools**: at 1440p the orbit fills the 1 024-page pool (5.6 pages allocated a frame
  instead of 1.3 with 6 144 or 8 192 texels a side), but no pool size changes the frame measurably at 1080p or 1440p
  (two rounds each; the runs' spread is about a millisecond): the default stays 4 096.
* The square and the hay cart at the start of the night (milestone 258's binary, the chimneys as they were) and after
  it (`docs/showcase/night_m258_m269.jpg`, left and right): the shadows soft from the sun's size, the chimney's dark
  puffs gone, the brazier's fire and smoke another of its states.
* The regression suite 48/48 exact.

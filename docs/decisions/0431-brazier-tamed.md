# 0431 — The brazier's fire and smoke: a smaller box, less fuel, thinner smoke

Status: **KEEP** (the showcase) · Branch `fellow/geometry` · Showcase: `showcase/scripts/rooftops_fire.gd` (`_brazier()`;
tools: `--burn_set_brazier=` new, `--gas_set_<kind>=` taking a vector as `x;y;z`) · Check: `climb_look.gd
--program=weather --view=brazier|square` on the RTX 5070 Ti laptop (1080p, `--fixed-fps 60`, frames over 16-44 s; the
GPU time with `--perf=1`) · Figure: `docs/showcase/brazier_m290.jpg`

## Problem

Milestone 290's look at the showcase at night on the RTX: the square's brazier was at times a column of pale pink flame
two to three metres tall, and by day under a large white cloud — milestone 269's observation, which decision 0413 had
put down to "one of the fire's states (a new log flaring), not the usual one" from three frames 40 apart. Followed for
16 to 44 seconds, it is the usual one: the brazier lights small, and as its three logs catch (`FellowBurnable3D`, their
volatiles feeding the gas, `flame_strength` 1) the flames grow, by 12-16 s into the column, the smoke into the cloud.

## Tried (the RTX, the brazier's view by day and at night)

| | what it did |
|---|---|
| the smoke's dissipation 0.25 → 0.6; with the soot 0.6 → 0.3 | the cloud a little smaller |
| the smoke's density 4 → 0.5; dissipation 1 and density 0.6 | most of the cloud gone; the flames as tall |
| the flames' temperature limited (1500, 1300 K), the cooling 1.2 → 2.5-3, the colour temperature 1.4 → 1 | thin streaky flames, or redder |
| the logs' `flame_strength` 0.4 | smaller flames; the cloud as large |
| the emitter's fuel 2.2 → 1.0 | the cloud as large; flames lying sideways |
| the logs 0.5, the emitter 1.2, the smoke's density 1 and dissipation 0.5 | flames about half a metre, a faint plume; over 44 s at night the flames blobs, at times lying along the rim |
| the same, the turbulence 4 → 2 | less often sideways |
| the same, the box 3 × 5.5 × 3 → 2.2 × 3.2 × 2.2 m | **flames as licking tongues** (the cells 5.7 cm instead of 9.8: a half-metre flame was five cells) |
| the same, the flames' brightness 16 → 8 | more orange at night, too faint by day |

The pink: the AgX tone mapper takes the overexposed orange of the column's core towards pink; the smaller flames are
less overexposed and read orange.

## Change

`_brazier()`: the gas box 2.2 × 3.2 × 2.2 m (its resolution 56 as before), the smoke's dissipation 0.5 and density 1,
the turbulence 2; the emitter's fuel 1.2 (the rain's damping and the restocking start from it); the logs'
`flame_strength` 0.5; the fire light 1.6 times the emission's (`fire_light_energy`: the smaller fire lit the square
about half as much); in the rain the smoke added 1.0 times its intensity (0.45 with the smoke four times as dense).

## Checks

* The brazier's view over 24-44 s, day and night (the figure: before, frames at 8 and 11 s; after, at 8 and 12 s):
  flames about half a metre that lick and flicker, sometimes leaning in the square's wind, a faint plume by day; no
  column, no cloud. At night the flames are orange where the column's core was pale pink.
* The square at night with the crowd (25 s): the old brazier's lit plume over the fountain gone; the fire a small
  bright point by the houses, its light on the paving a little smaller than the old fire's.
* The rain (weather 4): the old brazier steamed a white plume three metres high; the new one smokes a little. (In 5 of
  20 runs of this view, the old brazier's as well as the new one's, the GPU was lost or the run hung after its first
  saved frame: milestone 290's report.)
* GPU time of the frame at 1080p (`--perf=1`, eight seconds after ten, two runs each): the brazier's view at night with
  the crowd 9.62-9.76 ms against 9.67-9.78; the square at night 9.84-10.15 against 9.92-9.99 — the same.

## Decision

KEEP: the brazier burns as a brazier — flames about half a metre that lick and flicker, a faint plume by day — at the
GPU time it had. Decision 0413's tools gained the logs' properties and vectors.

# 0513 — The kit's crowds step aside

Status: **KEEP** (tools) · Branch `fellow/geometry` · `tools/fellow_agent/proto/` (`enemy.gd`'s `avoidance`,
`character.gd`'s `avoided`), `tools/fellow_agent/proto_square/` · Check: `selftest.py` on lavapipe, the square's
`play` steps, a measurement of the crowd with avoidance on and off

## Problem

Decision 0512 put a crowd in the kit (passers-by: `P.Enemy` with `sight = 0`), shoved by the player and knocked by
boulders (decisions 0509-0510). People in a crowd also step aside before they touch; the kit's walked into each other
and stood pressed together until one was shoved. Decision 0510's record left it: avoidance, the other half of a crowd.

## Change

* `P.Enemy.avoidance` (off): an avoidance agent of its world's navigation map (`NavigationServer3D`'s RVO on the
  ground plane: its radius 0.12 m more than its capsule's, neighbours within 3 m, 1.2 s ahead, priority 0.5). Each
  tick it gives the agent the velocity it wants and walks with the velocity the server worked out from the tick before
  (one tick late); a guard chasing keeps it off by default, so it does not step aside from what it chases.
* `P.Character.avoided` (off): an agent of priority 1 the crowd steps aside from, its own way unchanged.
* `proto_square/`: its passers-by avoid, and its player is avoided.

## Measurements

The square headless, the boulders stopped, the passers-by sampled every 0.1 s for 15 s (two runs each, restarted
between): pairs of passers-by touching (their axes nearer than 0.66 m) **0 and 0** per sample with avoidance, 0.10 and
0.13 without (15-20 touching samples a run). The player walking 18 m through the square: 0 passers-by touched with
avoidance in both runs, 0 and 1 without. The square's `play` steps (34, a new one: no two touch over 5 s) pass; the
selftest: 62 of 62.

## Decision

KEEP: off by default (a guard should not step aside from its prey), on for a crowd.

## Not done

* Avoidance of the static world (stalls, walls): the agents avoid each other; the navigation mesh's paths keep them
  off the stalls, and the kit's stuck rule picks another way.
* Rigid bodies as obstacles to step aside from (a boulder coming): NavigationServer3D's obstacles are static or moved
  by hand; the crowd is knocked instead (decision 0509).

# 0518 — The kit's people stagger

Status: **KEEP** (tools) · Branch `fellow/geometry` · `tools/fellow_agent/proto/lean.gd` (new), `character.gd`,
`enemy.gd` (`stagger`, `lean`) · Check: the square's `play` steps

## Problem

Since decision 0514 a `CharacterBody3D` tells what pushed it and how hard. The kit's character and enemies were moved
by a boulder's knock or a shove (decisions 0509-0510), but their looks stayed upright: a boulder carried the player off
standing like a post. Milestone 357's report left it next: a hard knock seen as well as felt.

## Change

`lean.gd`: the looks (`visual`) tilted about the feet by each push the `pushed` signal tells of — the top moving the
way the push went, at the tilting speed a body toppling about its feet with its centre 0.9 m up would take from the
push's speed (its momentum over the body's `weight`) — and sprung back upright (1.5 Hz, half damped), at most 35
degrees; its yaw kept (the tilt applied in the looks' turned frame). `P.Character` and `P.Enemy` connect their own
`pushed` to it (`stagger`, 1: its share; 0: never) and step it after turning; `lean.degrees()` the tilt now,
`lean.most` the largest since it was set to 0. Without FellowEngine (no signal) nothing happens.

## Measurements

The square's `play` steps (headless):

* A passer-by the player walks into (its avoidance off for the step, so that it is shoved rather than stepping aside):
  leaning up to 4.1 degrees while shoved (the player's push of 450 N: 7.5 kg·m/s a tick).
* The player knocked by a 300 kg boulder: up to 24.7 degrees, 5.3 half a second later, 1.2 after a second, upright
  (under half a degree) after a second and a half.

The square's 38 steps pass.

## Decision

KEEP.

## Not done

* A real stagger of a skeleton (FellowPhysicalAnimation3D's balance, decision 0325) from the signal: the kit's people
  are capsules; a game with a rigged character connects `pushed` to `apply_hit()`.

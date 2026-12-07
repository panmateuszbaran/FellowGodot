# FellowEngine — milestone 339 report (a first start's pipeline order, measured without a GPU)

Status: **FINAL** (2026-12-07). Branch `fellow/geometry`. Decision 0496 (rejected). lavapipe in the cloud container (2
vCPUs), no GPU.

## Why

Milestone 336's next step: a first start that answers — on a GPU driver that has not compiled the game's pipelines,
the showcase's first frame waited 85-94 s for the ubershaders it draws with, queued behind the 668 that Godot asks for
as the scene's surfaces are set up. lavapipe compiles every pipeline anew at every start, so a first start can be
measured on the cloud's CPUs (`benchmarks/tools/lavapipe/first_frames.gd`).

## Tried

Decision 0496: the speculative compilations held back and submitted as many at a time as the worker threads (once a
frame, then also from each finishing one), a draw's own pipeline submitted at once ahead of them. Exact (the order of
compilation only).

| lavapipe, the first frame (and the 10th) | stock order | held |
|---|---|---|
| `games/swietliki` | 10.2, 10.3 s (27.1-27.8 s) | 16.6, 17.0 s (33.5-33.7 s) |
| `many_materials.gd`: 48 materials, two in view | 4.46 s (7.92 s) | 4.74, 4.76 s (7.96, 8.07 s) |

Rejected: a small scene's first frame needs most of what it sets up, and stock's order — queued as the scene loads —
keeps both threads compiling it from the start; held, the draws asked for theirs one at a time and waited for each (18
waits against 11). Where holding would matter, the showcase, the cloud's lavapipe runs out of memory.

## Next

1. The first start, on the RTX with a fresh driver: a draw list that finds a pipeline missing asks for all the rest of
   it misses at once (decision 0492's look-ahead), with or without the speculative queue held.
2. The `fellow_agent` toolkit for prototyping (milestone 337): helpers for the parts a game written from code spends
   its lines on (a HUD and menus, a third-person camera that keeps out of geometry).

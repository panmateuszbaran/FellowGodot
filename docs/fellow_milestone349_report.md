# FellowEngine — milestone 349 report (the prototyping kit in 2D)

Status: **FINAL** (2026-12-08). Branch `fellow/geometry`. Decision 0506 (tools). lavapipe in the cloud container
(2 vCPUs); no GPU.

## What

The kit made 3D games from code short; many prototypes are 2D, and 2D is what the cloud container draws fastest.
`proto/proto2d.gd` (`P2`) is the kit's 2D part, with the same game frame, HUD, screens and sounds:

* **A level from text**: `P2.level(self, rows)` — `#` ground (one body a run, grass where the air is above), `=` a
  platform jumped up through, `^` spikes and `~` water (hazards), any other character a spot (P, o, E, G...).
* **A platformer's feel**: `P2.Platformer` runs with acceleration, jumps with 0.1 s of coyote time and a press buffered
  0.12 s, cuts the rise when the jump is let go (a hop), falls faster than it rises, squashes and stretches.
* **An enemy**: `P2.Walker` walks to and fro, turning at walls and ledges; `meet(player)` is a stomp or a hurt.
* A sky with hills scrolling slower, coins, a flag, sparks, a camera kept inside the level, a shake.
* **Hop** (`tools/fellow_agent/proto_platformer/`): a 64 × 15-tile level, 13 coins, two walkers, spikes, water, a pit
  and a flag — 107 lines, the level's rows included.

## Measured

* Hop's 30 play steps pass headless in 0.56-0.6 s (0.84 s at 30 frames a second): a full jump of 110-135 px and a hop
  under half of it; a platform jumped up through; a coyote jump across the pit 0.05 s after the edge, none 0.17 s
  after; a stomp; a walker's hurt; the pit; spikes ending the round; restart; water; every coin and the flag.
* Looked at in a draft: the walkers had only their eyes (a rounded rectangle crossing itself was not drawn) — fixed.
* Recorded with sound at 1280 × 720, 30 frames a second: 13.9 s in 21 s.

## Checks

* `tools/fellow_agent/selftest.py`: 60 checks, none failed (the 3D examples on the changed `game.gd` too).
* No engine code changed: the image regression suite was not rerun.

## Next

1. A prototype playable from a link (a web export, the Compatibility renderer): Emscripten in the container, waiting
   for the owner's yes. 2D games are the natural first ones to share that way.
2. More of 2D as games need it: a top-down character, shooting, tiles from an image.

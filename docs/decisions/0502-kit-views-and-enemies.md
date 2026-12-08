# 0502 — The prototyping kit's views and enemies

Status: **KEEP** (tools) · Branch `fellow/geometry` · `tools/fellow_agent/proto/` (`first_person_camera.gd`,
`enemy.gd`; `follow_camera.gd`'s `top_down()`, `game.gd`'s `use_camera()`, `proto.gd`'s `cam_up` / `cam_down`
actions), `tools/fellow_agent/proto_arena/`, `selftest.py` · Check: `selftest.py` on lavapipe, the arena's `play`
steps headless and as a draft with its pictures looked at

## Problem

Decision 0499's kit made a game written from code a third of the lines, for one kind of game: a third-person character
behind a follow camera, things to collect, a clock. Milestone 342's next step was what other small games ask for
first — another view (from above, through the eyes) and something that comes after the player. Without them a game
spends its lines on a camera rig, mouse capture and look limits, and on an enemy's wandering, its sight and its
giving up, each with the ways it goes wrong (the player's own head in a first-person view; an enemy stuck on a wall;
one that chases the player on the title screen).

## Change

* `P.FirstPersonCamera` (`first_person_camera.gd`): at its target's eyes, turned by the mouse (captured while
  controllable, released outside play, captured again by a click) and by `cam_left/right/up/down` (Q / E, the right
  stick; `cam_up` and `cam_down` added to the default actions), pitch limited to ±80°. Its `yaw` has the follow
  camera's convention, so the kit's character walks the way it looks. The target's own looks are drawn on render layer
  19, which this camera leaves out: they still cast their shadow, and other cameras see them.
* `FollowCamera.top_down(pitch, dist, view)`: from 60° above the horizon and 34 m away, a field of view showing 22 m of
  ground (walls stand nearly upright), nothing pulling it in front of walls.
* `game.gd`'s `use_camera(c)`: the view switched — current, the one the player walks by, controllable as the mode says,
  looking the way the camera before it did.
* `P.Enemy` (`enemy.gd`): a CharacterBody3D that wanders round its home (rests between points), chases its target when
  it comes within `sight` with a clear ray from its eyes, gives up past `give_up` or `leash` from home, and walks home;
  it chases only a target that is controllable (the player in play), so on the title and end screens it wanders. Stuck
  for a second it picks another way (or, chasing, gives up). `touches(body)` for the game's `player.hit()`; signals
  `spotted` and `lost`; its own `rng` for the same walks every run.
* `proto_arena/`: a second example, ten coins in a walled arena with pillars, four guards, three hearts, V switching
  between the top-down, follow and first-person views; its `tests/play.json` plays every part of it.

## Measurements

| | lines | lines of code | characters |
|---|---|---|---|
| `proto_arena/main.gd` (the game) | 107 | 93 | 3 737 |
| `enemy.gd` (the kit) | 161 | 125 | 6 076 |
| `first_person_camera.gd` (the kit) | 96 | 64 | 3 519 |
| `top_down()`, `use_camera()`, the actions | 45 | | |

* The arena's play steps passed on their first run (39 steps: the views and their control, mouse look moving the yaw
  by exactly 400 px × 0.0025 rad and the pitch by 0.2 rad, walking the way the first-person camera looks, a guard
  spotting the player at 4.5 m, its hit taking a heart, giving up past 14 m and going home, collecting, restart, being
  caught) headless in 0.87-0.96 s; as a draft with 7 pictures 15.5-20 s on lavapipe.
* Looked at: the first top-down view (58°, 18 m, 42°) showed 14 m of a 44 m arena and its pillars leaning out; at 34 m
  with a narrow field of view it shows the arena's middle with the pillars upright. The coins, vertical discs, were
  dark lines from above: a glow round each.

## Checks

* `selftest.py`: 57 checks, none failed (the 55 of milestone 342, the kit's file list with the two new files, and two
  for the arena: `check` clean, its play steps pass), 2 min 32 s on lavapipe.
* The first example's and Świetliki's play steps are unchanged (Świetliki keeps its copy of milestone 342's kit).

## Next

* The prototype shared as a link: a web export published as an artifact (it needs Emscripten in the cloud container).
* Enemies that find a way round walls (a navigation mesh baked from the world the kit built).

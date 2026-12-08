# FellowEngine — milestone 345 report (the prototyping kit's views and enemies)

Status: **FINAL** (2026-12-08). Branch `fellow/geometry`. Decision 0502 (tools). lavapipe in the cloud container
(2 vCPUs); no GPU.

## What

Milestone 342's kit made a game from code a third of the lines for one kind of game: a third-person character behind
a follow camera. Its next step was what other small games ask for first:

* `P.FirstPersonCamera`: at the target's eyes, the mouse captured in play (released outside it, captured again by a
  click) and the right stick, pitch within ±80°; the kit's character walks the way it looks; the target's own looks
  are on a render layer this camera leaves out (they still cast their shadow).
* `FollowCamera.top_down()`: from 60° above and 34 m away with a narrow field of view (22 m of ground across the
  window, walls nearly upright), over the walls.
* `game.gd`'s `use_camera(c)`: the view switched, the player walking by it, its control as the mode says, looking the
  way the camera before it did.
* `P.Enemy`: wanders round its home, chases a target it can see within `sight` (only one that is controllable: on the
  title and end screens it wanders), gives up past `give_up` or `leash`, walks home; stuck for a second it picks
  another way; `touches()` for the game's `player.hit()`, signals `spotted` and `lost`.
* `tools/fellow_agent/proto_arena/`: ten coins in a walled arena with pillars, four guards, three hearts, V switching
  between the three views — 107 lines.

## Measured

| | lines | lines of code | characters |
|---|---|---|---|
| the arena (`main.gd`) | 107 | 93 | 3 737 |
| `enemy.gd` | 161 | 125 | 6 076 |
| `first_person_camera.gd` | 96 | 64 | 3 519 |

* The arena's 39 play steps passed on their first run, headless in 0.87-0.96 s: the three views and their control,
  the mouse turning the first-person camera by exactly what it moved, walking the way it looks, a guard spotting the
  player at 4.5 m and its hit taking a heart, giving up past 14 m and going home, collecting every coin, restart,
  being caught. As a draft with seven pictures: 15.5-20 s.
* Looked at, then changed: the first top-down view (18 m away, 42°) showed 14 m of the 44 m arena with its pillars
  leaning outwards — 34 m away with a narrow view now; the coins, upright discs, were dark lines from above — each has a
  glow.

## Checks

* `tools/fellow_agent/selftest.py`: 57 checks, none failed (the kit's file list with the new files; the arena checked
  and played; the first example played on the changed kit), 2 min 32 s on lavapipe.
* No engine code changed: the image regression suite was not rerun.

## Next

1. A prototype shared as a link (a web export published as an artifact): it needs Emscripten in the cloud container,
   a download of several hundred megabytes waiting for the owner's yes.
2. Enemies that find their way round walls: a navigation mesh baked from the world the kit built.
3. The RTX: milestone 344's lazy shader compile with a pool of 24 threads; the showcase's first start.

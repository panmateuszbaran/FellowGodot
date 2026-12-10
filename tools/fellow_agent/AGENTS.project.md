# Working on this project (for AI agents)

This is a game project for **FellowEngine**, a fork of Godot 4.7 with its own nodes (water, rain, snow, wind,
lightning, weather, smoke and fire, burning objects, HLOD, world streaming, motion matching). Scenes (`.tscn`) and
scripts (`.gd`) are text: edit them directly, then check the result yourself with the toolkit below — every command
prints JSON and exits 0 (fine), 1 (ran, found problems) or 2 (could not run).

```
T={{FELLOW_AGENT}}
python $T import   --project .                                    # after adding or changing assets (an editor build)
python $T check    --project .                                    # every scene and script: load, instantiate, run 5 frames
python $T capture  --project . --scene res://main.tscn --out /tmp/shot          # the scene's camera, or a framed view
python $T capture  --project . --scene res://level.tscn --views iso,top,front --out /tmp/views   # + sheet.png
python $T describe --project . --scene res://level.tscn           # the node tree as data
python $T run      --project . --scene res://main.tscn --seconds 10              # frame times, errors, the last frame
python $T run      --project . --scene res://main.tscn --passes      # + the GPU's time by render pass
python $T compare  before.png after.png --out diff.png            # did a change alter the picture?
python $T api FellowWater3D                                       # a class's reference (members, methods, signals)
python $T api --search wetness                                    # find classes and members by name

python $T live start --project . [--draft]                        # the game running, stepped: it moves only on command
python $T live key Enter ; python $T live key W --hold 1.5        # keys (Godot's names); `live action jump`, `live click x y`
python $T live eval "scene.player.position"                       # any GDScript in the running game; `scene` is its root
python $T live wait 2 ; python $T live shot /tmp/now.png          # game time; a screenshot (look at it)
python $T live tree --depth 2 ; python $T live reload ; python $T live stop
python $T play --project . --steps tests/play.json --out /tmp/play   # keys, waits, asserts, screenshots from a list
python $T play --project . --steps tests/play.json --draft --size 640x360 --fps 30 --record /tmp/play.mp4   # a video, sound too
```

The engine binary comes from `--godot` or `$FELLOW_GODOT`; use an **editor build** for `import`, `check` and `run`
(a release export template does not check scripts' errors: a call on null crashes it).

## Playing the game while you build it

`live` is the fastest way to see a game work: start it once, then press keys, read and change anything with `eval`
(an expression's value, or statements with `return`), advance time with `wait`, and take screenshots. The game is
stepped: it does not move between commands. Every answer lists the errors (file and line) and printed lines since the
previous one. After editing scripts or scenes, `live reload`. Without a GPU, `--draft` makes pictures 2-3x faster,
and only screenshots are drawn (the first one compiles the shaders: it can take half a minute). For a check to repeat
after each change, write the steps as a `play` file (`{"key": "W", "hold": 1.5}`, `{"assert": "scene.got == 1"}`,
`{"shot": "walk"}`) and keep it in the project. MCP clients get the same as tools from `.mcp.json` (`init --mcp`).

## Writing a game from code: the prototyping kit

If the project has `res://proto/` (`python $T init --proto --project .` puts it there), a game's main script is its
world and its rules, and the kit does the rest — title, end and pause screens, restart, input actions (keyboard and
gamepad), a third-person character, cameras (one that keeps out of walls, a top-down one, first-person), enemies that
chase, a HUD that fits a phone:

```
extends "res://proto/game.gd"              # _setup() once, _reset() each round, _play(dt) the rules, finish(win, ...)
const P = preload("res://proto/proto.gd")  # P.environment, P.terrain, P.box, P.sample, P.multimesh, P.Group, P.hud ...
```

Read the head of `proto/proto.gd` for the builders and `proto/game.gd` for the hooks. Set `player` (a
`P.Character`), `camera` (a `P.FollowCamera`, `.top_down()` for a view from above, or a `P.FirstPersonCamera`;
`use_camera(c)` switches) and `hud` in `_setup()`; `P.Enemy` wanders and chases a target it sees (round walls after
`P.navigation(self)`); `P.sound(self, "coin")` is a sound made from code (no files), `P.crate()` a box to push, `P.ball()` a boulder to roll
(with FellowEngine it knocks the player and enemies, who have a `weight`; an enemy with `sight = 0` and no target is a
passer-by, shoved aside — `proto_square/`; with `avoidance` a crowd steps aside, from the player too if `player.avoided`).
`P.grass(self, transforms)` is grass that sways in a FellowWind3D and parts round the characters, enemies, balls and cars (balls and cars leave a path lying down).
`P.weather(self, "rain")` is FellowEngine's weather ("drizzle", "storm" with lightning, "snow", "blizzard", "wind"), best with
`P.environment(self, "overcast")`: wet streets and puddles, or snow that keeps the people's footprints and the cars' and
balls' grooves (Forward+ and Mobile; the drops and flakes everywhere).
`P.fire(self, position, "campfire")` is FellowEngine's simulated fire ("torch", "bonfire", "smoke"): flames and smoke that
light and are heard round them (Forward+ and Mobile; on Compatibility a glow and a light stand in);
`.get_node("Emitter").emitting = false` puts it out. Weather that builds and fires lit as play: `proto_beacons/`.
`P.car(self, position, color)` is a car (FellowEngine's vehicle) driven by the same actions — set it as `player`, and a
`P.FollowCamera` with `chase = true`; `P.path(points)` and `P.road(self, frames)` lay a road (`proto_racing/`); a car with
`route = frames` and `autopilot = true` drives itself along it (rivals, traffic), `progress()` how far round.
A 2D game: the scene's root a Node2D, the same `game.gd`, and `const P2 = preload("res://proto/proto2d.gd")` — a level
from text rows (`P2.level(self, ["  o  ", "P ===", "#####"])`), `P2.Platformer`, `P2.Walker`, `P2.camera()`; see
`proto/proto2d.gd`'s head. The actions are
`move_left/right/forward/back`, `jump`, `sprint`, `cam_left/right/up/down`, `start`, `restart`, `pause`.

## How to check a change

1. `check`: no `errors` (each has `file`, `line`, `message` and, for scripts, `script_location` and
   `script_backtrace`). Warnings are listed and do not fail.
2. `capture` the scenes you changed and **look at the PNGs** (or `sheet.png`): `stats.blank` true means a flat image
   (nothing rendered, a missing light or camera); `preview_lighting_added` says the toolkit lit a scene that has no
   light of its own (a game would show it dark).
3. For a visual change that should not alter other scenes, `capture` before and after and `compare` (captures run at a
   fixed frame rate and are the same every run on the same machine and build).
4. For performance, `run` and read `frame_ms` (p50, p95, p99) and `gpu_ms_mean`; when the GPU is the limit, `run
   --passes` lists its render passes longest first (`gpu_passes`: milliseconds a frame, share of the frame).
5. For a game meant for the web or phones, `play` it with `--renderers forward_plus,mobile,gl_compatibility` (the
   web's renderer is Compatibility; without a GPU add `--mobile-full-precision`) and look at `renderers_sheet.png`:
   no SDFGI, SSAO, SSR or volumetric fog on the other two.

## Conventions

* GDScript with static types (`var x: int`, `func f() -> void`); Godot's style (tabs, snake_case, PascalCase classes).
* Prefer editing `.tscn` text for structure and properties; keep `uid://` references as they are.
* FellowEngine's project settings are under `rendering/fellow/` (documented in the engine's
  `docs/FELLOWENGINE_OPTIONS.md`); its nodes do nothing in the editor that needs a running game (the weather, the
  simulations).

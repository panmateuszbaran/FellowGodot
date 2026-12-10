# fellow_agent — FellowEngine's toolkit for AI agents (milestone 51)

Commands an agent (or a script, or CI) runs to check its own work in a FellowEngine project without a person at the
editor. Each prints JSON and exits 0 (fine), 1 (ran, found problems) or 2 (could not run). Decision record:
`docs/decisions/0152-agent-toolkit.md`.

```
python tools/fellow_agent/fellow_agent.py <command> --help
```

| command | what it does | needs |
|---|---|---|
| `capture --project P --scene res://x.tscn [--views iso,top,front] [--size 1280x720] --out D` | renders the scene from its camera or framed views; `view_*.png`, `sheet.png`, `report.json` (image and rendering statistics, errors) | a renderer (a display, or xvfb-run on Linux) |
| `describe --project P --scene res://x.tscn` | the node tree as data: classes, transforms, bounds, non-default properties | headless |
| `check --project P [--scenes a,b]` | loads every script and scene, runs each scene 5 frames; errors per file with line and backtrace; every node's configuration warnings (the Scene dock's warning icons: a gas emitter outside its volume, a CollisionShape3D without a shape), reported without failing the check | headless (`--render` to run RenderingDevice nodes); the warnings need an editor build |
| `run --project P --scene res://x.tscn --seconds 10 [--passes]` | frame time mean and percentiles, GPU time, errors, the last frame; `--passes`: the GPU's time by render pass, longest first (`gpu_passes`: milliseconds a frame and share of the frame's passes; decision 0245) | a renderer |
| `compare a.png b.png [--out diff.png]` | mean and largest difference, pixels over a threshold, PSNR | Python only |
| `import --project P` | imports the project's assets | an editor build |
| `api ClassName` / `api --search text` | the class reference from this repository's XML | Python only |
| `init --project P [--mcp] [--proto]` | writes `AGENTS.md` into a game project (from `AGENTS.project.md`); `--mcp` also `.mcp.json` for the MCP server; `--proto` the prototyping kit in `res://proto/` (milestone 342, below) | Python only |
| `live start --project P [--scene S] [--draft] [--headless]`, then `live eval\|key\|action\|click\|type\|wait\|shot\|tree\|get\|set\|call\|resize\|reload\|stop` | a running game an agent drives command by command (milestone 337, below) | a renderer for `shot` |
| `play --project P --steps steps.json [--draft] [--headless] [--record play.mp4 --fps 30] [--renderers forward_plus,mobile,gl_compatibility [--mobile-full-precision]]` | a scene played through a list of steps (keys, waits, evals, asserts, screenshots); a report, exit 1 when an assert fails; `--record`: a video of the play with its sound; `--renderers` (milestone 370): the steps once with each renderer and `renderers_sheet.png`, the screenshots side by side | a renderer for screenshots; ffmpeg for `--record` |

The engine: `--godot`, `$FELLOW_GODOT`, or the newest `bin/godot.*` (editor builds first). Use an editor build for
`check` and `run`: release templates do not check scripts' errors. A capture renders at a fixed frame rate (`--fps`,
60) with the global random sequence seeded (`--seed`, 1): the same picture every run of a build on one machine (on
lavapipe bit for bit; `tools/fellow_regression/` relies on it).

How it works: `fellow_agent.py` runs `godot --path <project> -s tools/fellow_agent/fellow_agent.gd -- --cmd=...`;
the script is the main loop, catches errors through a `Logger`, and prints `FELLOW_AGENT {json}`; the wrapper adds
the log's other error lines and writes `report.json` and `engine.log` to `--out`.

Self-test: `python tools/fellow_agent/selftest.py --godot <editor build> --out <new directory>` (every command on
`test_project/`, with three planted faults and, from milestone 52, a misplaced gas emitter whose configuration warning
must be reported).

## A running game (milestone 337: `live`, `play`, the MCP server)

Decision record: `docs/decisions/0494-live-game-for-agents.md`. `fellow_live.gd` runs as the main loop, instantiates
the scene (the project's main scene by default) and answers JSON requests on a local TCP port; `fellow_live.py` is the
client (`live`, `play`), `fellow_mcp.py` the MCP server.

```
T=tools/fellow_agent/fellow_agent.py
python $T live start --project games/swietliki --draft     # stepped; only screenshots draw; draft pictures
python $T live key Enter                                   # a tap (--hold 1.5, --down, --up); `live action jump`
python $T live eval "scene.player.position"                # an expression's value
python $T live eval 'scene.lamp = 5
print(scene.mode)
return scene.got'                                          # statements; `await wait(0.5)` advances the game
python $T live wait 2                                      # two seconds of game time (--frames 10)
python $T live shot /tmp/now.png                           # the game's time stands still while it settles
python $T live tree --depth 2                              # classes, positions, UI rects, text, scripts
python $T live reload                                      # after editing the scene or its scripts
python $T live stop
python $T play --project games/swietliki --steps games/swietliki/tests/play.json --draft --out /tmp/play
```

* **Stepped** (the default): the game advances only while a command asks for time — a `wait`, a held key, the awaits
  of an `eval` — so nothing changes while the agent thinks, and the same commands give the same game (`--fixed-fps`).
  `--realtime` runs it on its own, every frame drawn (on a GPU, to watch it).
* Every answer has `errors` (file, line, message, script backtrace; an eval's own lines as `<eval>:N`) and `prints`
  since the previous answer; the exit code is 1 when the answer is not ok or reports errors.
* **Only screenshots draw**: without a GPU the game runs at the speed of its scripts; the first screenshot compiles the
  scene's pipelines (8-26 s on lavapipe), later ones take a frame or a few. `--draft` turns SDFGI, volumetric fog,
  SSAO, SSIL, SSR, MSAA and TAA off (2-3x faster frames on lavapipe); `--headless` has no renderer at all.
* Sessions have names (`--name`, several games at once), live in `$TMPDIR/fellow_live/`, and quit after 30 minutes
  without a command.
* `play` steps: `{"key": "W", "hold": 1.5}`, `{"key": "Enter"}`, `{"action": "jump"}`, `{"click": [x, y]}`,
  `{"text": "abc"}`, `{"wait": 0.5}`, `{"frames": 10}`, `{"eval": "code", "expect": value}`, `{"assert": "expr"}`,
  `{"shot": "name"}`, `{"resize": [390, 844]}`, `{"set": [node, property, value]}`, `{"call": [node, method, args...]}`,
  `{"reload": true}`, `{"note": "..."}`.
* `play --record play.mp4` (milestone 348): Godot's Movie Maker records every frame the steps draw and the game's
  sound mixed for exactly that frame (a stepped game draws only while a step asks for time: waiting for the agent
  leaves no frames); ffmpeg makes an H.264 and AAC MP4 of the window's size. `--fps 30` halves the frames to draw;
  `--draft` and a small `--size` make it quick without a GPU (the arena's 23 s at 640 × 360 in under 2 minutes).
  Without ffmpeg the frames and `frame.wav` are left in the output's `movie/`.
* **MCP** (`fellow_mcp.py`, stdio): `game_start`, `game_eval`, `game_input`, `game_wait`, `game_screenshot` (an image),
  `game_tree`, `game_reload`, `game_stop`, `project_check`, `scene_capture` (images), `class_reference`. A client's
  configuration — `init --mcp` writes it into a game project as `.mcp.json`:

```
{"mcpServers": {"fellow": {"command": "python3", "args": ["<repo>/tools/fellow_agent/fellow_mcp.py"],
                           "env": {"FELLOW_GODOT": "<an editor build>"}}}}
```

## The prototyping kit (milestone 342: `proto/`)

Decision records: `docs/decisions/0499-prototyping-kit.md`, `0502-kit-views-and-enemies.md` (milestone 345),
`0503-kit-navigation.md` (346), `0504-kit-sound-and-weight.md` (347), `0506-kit-2d.md` (349), `0512-kit-crowds-and-boulders.md` (355), `0513-kit-avoidance.md` (356), `0515-foliage-pushers.md` (358), `0517-kit-cars.md` (360), `0518-kit-stagger.md` (361), `0519-kit-rivals.md` (362), `0520-trampled-plants.md` (363). GDScript a game written from code builds on, so that its
script is its world and its rules: `init --proto --project P` copies it into the project's `res://proto/` (a copy: a
game keeps working as the kit changes; `--force` updates it).

| file | what |
|---|---|
| `proto/game.gd` | the game's frame: extend it and fill `_setup()` (once), `_reset()` (each round), `_play(dt)` (the rules), `_idle(dt)`; a title screen, play, `finish(win, heading, text)`'s end screen, restart (R), pause (Esc); the default input actions; `player` and `camera` controllable only in play, `hud` hidden on the title; `use_camera(c)` switches the view |
| `proto/proto.gd` | static builders: `input`, `environment` (day, dusk, night, overcast, studio), `weather` (rain, drizzle, storm, snow, blizzard, wind: FellowEngine's rain or snow, wind and lightning, milestone 374), `fire` (campfire, torch, bonfire, smoke: FellowEngine's simulated flames and smoke, lit and heard, milestone 377), `mat`, `glow`, `omni`, `burst`, `terrain` (a height function: mesh and collider), `water`, `box`/`cylinder`/`sphere` (solid or not), `sample`/`spaced` (scattering), `multimesh`, `grass` (clumps of blades that sway in a FellowWind3D and part round the characters, milestone 358), `foliage_pusher`, `solids` (colliders for a multimesh's copies; `LAYER_CAMERA` blocks only the camera), `navigation` (a navigation mesh baked from the solid world), `crate` (a rigid box), `ball` (a rigid ball: a boulder to roll, milestone 355), `car` (FellowEngine's vehicle driven by the movement actions: car.gd, milestone 360; its rear wheels leave tracks in `grass`, milestone 372), `path` (a smooth loop through points, a frame every few metres) and `road` (a strip along it), `sound` (a player of a sound made from code), `figure`, `Group` (things to collect), `ui`, `hud` (two panels that stack on a phone), `label`, `bar`, `hearts`, `screen` |
| `proto/character.gd` | `P.Character`: a third-person CharacterBody3D (walk, run, jump relative to the camera; `hit()` knocks back and blinks); with FellowEngine's body it climbs steps up to 0.3 m, pushes crates and balls and weighs on what it stands on, is knocked by rolling boulders and shoves people (its `weight`, milestone 355; `hit(from, 0, 0)` a hit that leaves the knock to what hit it; `avoided`: a crowd steps aside from it, milestone 356); grass parts about its legs (a FellowFoliagePusher3D, milestone 358) and lies trampled behind it (`trample`, milestone 363); a push tilts its looks, sprung back upright (`stagger`, `lean`: milestone 361); signals `jumped`, `landed` |
| `proto/proto2d.gd` | `P2`, for 2D games (milestone 349; the scene's root a Node2D, the same `game.gd`, HUD, screens and sounds): `level(self, rows)` a level from text rows (`#` ground with grass, `=` a platform jumped up through, `^` spikes, `~` water, any other character a spot: P, o, E, G...), `sky`, `figure`, `coin`, `flag`, `burst`, `camera` (a smoothed Camera2D kept in the level), `shake` |
| `proto/platformer.gd` | `P2.Platformer`: run, jump with coyote time, a buffered press and a short hop when let go early; `hit(from)`, `bounce()`; signals `jumped`, `landed` |
| `proto/walker.gd` | `P2.Walker`: an enemy walking to and fro, turning at walls and ledges; `meet(player)` is "stomp" (it is squashed) or "hurt" |
| `proto/sfx.gd` | `Sfx.make("coin")`: sound effects synthesized from code into an AudioStreamWAV (coin, jump, hit, explosion, blip, powerup, laser, alarm, step, win, lose, or a spec: wave, pitch slide, notes, vibrato, low-pass, envelope), cached |
| `proto/follow_camera.gd` | `P.FollowCamera`: behind and above its target, turned with Q / E, pulled in front of walls, hills and tree crowns (a sphere cast); `.top_down()`: from high above with a narrow view, over the walls; `chase`: it swings round behind the target's back (a car) |
| `proto/feet.gd` | footprints in `P.weather`'s snow (milestone 374): two FellowSnowTracker3D put down in turn as its parent walks (P.Character and P.Enemy carry one); `draw_as_moving(root)` puts the meshes on render layer 20, which the rain's shelter leaves out |
| `proto/car.gd` | the script `P.car()` puts on its FellowVehicle3D: move_forward the throttle, move_back the brake (held at a standstill: reverse), move_left / move_right the steering, jump the handbrake; braked outside play; `place(pos, yaw)`, `speed_kmh()`, `upright()`, `heading()`; milestone 362: a `route` (a `P.path()`'s frames) for `progress()` and `laps`, and with `autopilot` it drives itself along it (`lane`, `grip`, `top_speed`, `look_ahead`): opponents, traffic |
| `proto/first_person_camera.gd` | `P.FirstPersonCamera`: at its target's eyes, the mouse (captured in play) and the right stick; the character walks the way it looks; the target's own looks hidden from it only |
| `proto/enemy.gd` | `P.Enemy`: wanders round its home, chases a controllable target it sees (a ray to it) within `sight`, gives up past `give_up` or `leash`, goes home; round walls on the world's navigation mesh (`P.navigation(parent)` bakes it from the solid world, milestone 346); `touches(body)` for the game's `hit()`; signals `spotted`, `lost`; a `weight` (70 kg, milestone 355): with FellowEngine's body a boulder knocks it and the player shoves it — `sight = 0` and no target makes a passer-by for a crowd; `avoidance` (milestone 356): it steps aside from the others that avoid and from a character with `avoided`, before they touch (NavigationServer3D's agents); a push tilts its looks (`stagger`, milestone 361) |
| `proto/lean.gd` | the stagger of the character's and enemies' looks: each push FellowEngine's `pushed` signal tells of tilts `visual` about the feet the way it went, sprung back upright; `lean.degrees()`, `lean.most` |

```
extends "res://proto/game.gd"
const P = preload("res://proto/proto.gd")

func _setup() -> void:
	title = "Gems"
	P.environment(self, "day")
	P.terrain(self, func(x, z): return sin(x * 0.15) * 1.5, 60)
	var pl := P.Character.new()
	P.figure(pl.visual, Color(0.8, 0.3, 0.25))
	add_child(pl)
	var cam := P.FollowCamera.new()
	cam.target = pl
	add_child(cam)
	pl.camera = cam
	player = pl
	camera = cam
```

`proto_example/` is a whole game on it (eight gems in a minute on a meadow of grass: 87 lines) with its `play` steps; `proto_arena/` another
(about 130 lines: ten coins in a walled arena, four guards that chase round its walls, three hearts, V switching between
the top-down, follow and first-person views, crates to push, a dais to step up on, sounds); `proto_square/` a crowded
market square (milestones 355-356, 153 lines: eighteen passers-by who step aside and are shoved when they do not,
boulders rolling down a ramp that knock whoever they meet — a hard knock a heart, from the player's `pushed` signal —
eight coins, three hearts); `proto_racing/` a car round a track (milestones 360-362, 152 lines: `P.car()` — FellowEngine's
vehicle driven by the movement actions — on a road from `P.path()` and `P.road()`, tyre walls, six gates in turn, three
laps against three rivals that drive themselves, the player's place, a camera that chases behind it); `proto_platformer/` a 2D one (107 lines: a level drawn as 15 rows of text, coins, two
walkers to stomp, spikes, water, a pit, a flag); `proto_beacons/` the weather and fire as play (milestone 387, 150 lines:
five beacons on the hilltops at dusk to light with F before a drizzle builds into a storm — `P.weather()`'s rain and wind
raised over two and a half minutes, lightning at the end, `P.fire()` on each beacon lit). The six play the same on the
Mobile and Compatibility renderers (the web's; milestone 367: their `play` steps pass drawn on both; Compatibility draws
no fire, `P.fire()` puts a glow and a light in its place), where the presets that light with SDFGI on Forward+ take a dim
fill of the sky's colour instead of the whole sky. `games/swietliki` was rewritten on it (914 lines by hand → 302, with
pause and a gamepad besides). A preload, not a `class_name`: a project never opened in the editor has no global class
cache.

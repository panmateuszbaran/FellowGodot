# 0494 — A running game an agent drives: `live`, `play` and an MCP server

Status: **KEEP** (tools) · Branch `fellow/geometry` · `tools/fellow_agent/` (`fellow_live.gd`, `fellow_live.py`,
`fellow_mcp.py`, `fellow_draft.gd`; `fellow_agent.py`'s `live`, `play`, `capture --draft`, `init --mcp`;
`selftest.py`, `test_project/scenes/counter.tscn`) · Check: `selftest.py` on lavapipe, `games/swietliki`

## Problem

The same small game (`games/swietliki`: a night valley, a third-person player, fireflies to collect, wisps to avoid)
written by an agent from code in Three.js and in FellowEngine, both checked without a GPU (the Project's
`claude/prototyping_comparison_swietliki.md`): the FellowEngine version ran right the first time, but took about 22
minutes against 12.5 — 16 of them waiting for lavapipe to draw. To see its game an agent had to write a 140-line
SceneTree script (`tests/play_test.gd`: simulated keys, teleports, state checks, screenshots) and run it with a
renderer drawing every frame: 7 min 35 s at 20 frames a second for 8 screenshots. The Three.js version had what an
agent needs at hand: a browser it drives (Playwright), `page.evaluate` to read or change anything in the running game.

## Change

**`fellow_live.gd`**, a SceneTree script run as the main loop (`-s`, outside the project, as `fellow_agent.gd`): it
instantiates the scene (the project's main scene by default) and serves JSON requests, one per line, on a local TCP
port. Every answer carries the errors (file, line, message, the script's backtrace) and printed lines since the
previous one (a `Logger`), the frame and the game's time. Requests: `eval` (GDScript: an expression's value, or
statements run as a function body; `scene`, `tree`, `root`, `node(path)`, `await wait(s)`, `await frames(n)`; an
error in the code is reported at its own line, `<eval>:N`), `input` (keys by Godot's names with modifiers, input
actions — an unknown one answered with the project's list — clicks, mouse moves, typed text; a tap, held for seconds,
or down/up), `wait` (seconds of game time, or frames), `screenshot`, `tree` (classes, global positions, UI rects,
visibility, text, scripts), `get`/`set`/`call`, `resize`, `reload` (the scene and its scripts read again), `quit`.

* **Stepped** (the default for agents): between requests the main loop waits inside the script's `_process`, so the
  game advances only while a request asks for time (a wait, a held key, the awaits of an eval), nothing changes while
  the agent thinks, and with `--fixed-fps` the same requests give the same game.
* **Only screenshots draw** (stepped's default): the root viewport is inactive except for a screenshot's frames, the
  first frame included, so a game's logic runs at the speed of its scripts and physics on a CPU renderer and only a
  picture pays for drawing (the pipelines' compilation included). The tree is paused while a picture settles (4
  frames for SDFGI and TAA, 1 in a draft), so a screenshot does not move the game.
* **Draft** (`fellow_draft.gd`; `live`/`play --draft`, `capture --draft`): SDFGI, volumetric fog, SSAO, SSIL, SSR,
  MSAA and TAA off in every environment of the tree, before each picture; shadows, fog, glow and the UI stay.

**`fellow_live.py`**: `fellow_agent.py live start` launches a session (a detached process, under `xvfb-run` without a
display, `--headless` for logic only), `live eval|key|action|click|type|wait|shot|tree|get|set|call|resize|reload|
ping|send|stop|list` each connect, send one request, print the answer and exit 0, or 1 when it is not ok or reports
errors; sessions have names, and a game quits after 30 minutes without a request. **`fellow_agent.py play`** runs a
scene stepped through a JSON list of steps (`key`/`action`/`click`/`text` with `hold` or `down`, `wait`, `frames`,
`eval` with `expect`, `assert`, `shot`, `resize`, `set`, `call`, `reload`, `note`) and writes a report: exit 1 when an
assert fails or a step reports errors. **`fellow_mcp.py`**: the same as an MCP server (stdio, standard library):
`game_start`, `game_eval`, `game_input`, `game_wait`, `game_screenshot` (the picture returned as an image),
`game_tree`, `game_reload`, `game_stop`, and `project_check`, `scene_capture`, `class_reference` over the toolkit's
commands; `fellow_agent.py init --mcp` writes a game project's `.mcp.json`.

## Measurements

lavapipe on the cloud container's 2 vCPUs, the editor build of milestone 335, `games/swietliki` at 1280x720:

| the play test (16 s of play, 8 screenshots, the same checks) | time |
|---|---|
| `tests/play_test.gd`, every frame drawn at 20 frames/s | 7 min 35 s |
| the same at 10 frames/s | 4 min 22 s |
| the same, `RenderingServer.render_loop_enabled = false` between screenshots | 14 min 54 s (every frame drawn: below) |
| the same, the root viewport inactive between screenshots | 2 min 38 s (640x360: 1 min 10 s) |
| **`play --steps tests/play.json`** | **69.8, 72.8 s** (two runs) |
| **`play --draft`** | **36.7, 37.1 s** |
| **`play --headless`** (the checks, no screenshots) | **0.9 s** |

* A session starts in 0.2 s headless, 0.9-2.0 s with a renderer; an `eval` answers in 1-3 ms, a held key of 1.8 s
  of game time in 27-75 ms.
* A frame of the game drawn, after its pipelines: 1.0-2.2 s, a draft 0.4-0.6 s. The first frame drawn compiles the
  scene's pipelines: 8.5 s, a draft's (its variants not in the cache yet) 21.8-25.6 s — in a live session the first
  screenshot pays it (it had been the first command's: 16-46 s for a tap of Enter), later screenshots 0.76 s (a draft).
* Godot's quirk: `render_loop_enabled = false` does not stop drawing. `Main::iteration` calls
  `RenderingServer::draw(false)` while `RenderingDevice::has_pending_resources_for_processing()`, set for the frames
  in flight whenever an RD resource is freed, and `draw(false)` draws every viewport, only not presenting. Świetliki's
  HUD frees one every frame: its lantern bar, a `ProgressBar` whose value changes every frame, has rounded
  `StyleBoxFlat`s, drawn as triangle arrays — a polygon's buffers made anew and the old ones freed at each redraw
  (hidden, the frames were not drawn; a material changed every frame frees nothing). Deactivating the viewport works;
  decision 0495 fixes the main loop.
* `selftest.py`: 51 checks, none failed — the toolkit's 29 and 22 new (a headless stepped game: values, a tap, the
  game standing still between commands, half a second of game time to 0.02 s, an action held 15 ticks, an unknown
  action named with the project's, statements with prints, an error at `<eval>:1`, set/tree/call, an edited script
  recompiled by `reload`, no screenshot headless, a stopped game gone; a 3D scene without a camera said so, a draft
  screenshot of a rendered game; `play` passing and a failing assert reported; the MCP server's tools driving a game;
  `init --mcp`). 2 min 18 s on lavapipe.

## Rejected

* `RenderingServer.render_loop_enabled = false` between screenshots (above: 2x slower than drawing at 20 frames a
  second, the frames drawn anyway).
* The first frame drawn when a session starts ("the window's first picture"): it costs the pipelines' compilation,
  8-26 s on lavapipe, before the first command answers.

# FellowEngine — milestone 337 report (a running game an agent drives)

Status: **FINAL** (2026-12-07). Branch `fellow/geometry`. Decision 0494 (tools). Everything on lavapipe in the cloud
container (2 vCPUs), no GPU.

## Why

The owner asked whether FellowEngine is worth the time when an agent prototypes playable games in Three.js in half an
hour. The test: one small game, written by the agent from code twice — in Three.js and in FellowEngine
(`games/swietliki`) — from one spec, both checked without a GPU (the Project's
`claude/prototyping_comparison_swietliki.md`). The FellowEngine version ran right the first time and its errors were
caught in under a second, but it took about 22 minutes against 12.5: 16 of them waiting for lavapipe to draw, and a
140-line script written to drive the game. The engine was not the slow part; the tools around a running game were.

## What it adds

* **`fellow_agent.py live`**: `live start` launches a game (the project's main scene by default; under `xvfb-run`
  without a display; `--headless` for logic only); `live eval|key|action|click|type|wait|shot|tree|get|set|call|resize|
  reload|stop` each send one request and print the answer. Stepped by default: the game advances only while a command
  asks for time. Every answer has the errors (file, line, backtrace; an eval's own lines as `<eval>:N`) and printed
  lines since the previous one. `reload` recompiles the scripts whose text changed and makes the scene new; a parse
  error comes back with its file and line.
* **`fellow_agent.py play`**: a JSON list of steps (keys, waits, evals with `expect`, asserts, screenshots), a report,
  exit 1 when an assert fails. `games/swietliki/tests/play.json` replaces the hand-written `tests/play_test.gd`.
* **`fellow_mcp.py`**: the same for MCP clients (Claude Code, Claude Desktop): `game_start`, `game_eval`, `game_input`,
  `game_wait`, `game_screenshot` (an image), `game_tree`, `game_reload`, `game_stop`, `project_check`,
  `scene_capture`, `class_reference`. `init --mcp` writes a project's `.mcp.json`.
* **Without a GPU**: only screenshots draw, the first frame included; `--draft` (`live`, `play`, `capture`) turns
  SDFGI, volumetric fog, SSAO, SSIL, SSR, MSAA and TAA off.

## Measured

| the Świetliki play test (16 s of play, 8 screenshots) on lavapipe at 1280x720 | time |
|---|---|
| the hand-written script, every frame drawn at 20 frames/s | 7 min 35 s |
| `play` | 69.8, 72.8 s |
| `play --draft` | 36.7, 37.1 s |
| `play --headless` (the checks, no pictures) | 0.9 s |

A session starts in 0.2 s (headless) to 2 s; an eval answers in 1-3 ms; a drawn frame takes 1.0-2.2 s, a draft's
0.4-0.6 s; the first picture of a session compiles the scene's pipelines (8-26 s), later pictures take 0.8 s in a
draft. With these tools the game of the comparison would have taken about 10 minutes, the Three.js version's time.

Found on the way: Godot's `RenderingServer.render_loop_enabled = false` does not stop drawing — `Main::iteration` calls
`RenderingServer::draw(false)` in the frames after any RD resource was freed, and that draws every viewport, only not
presenting; Świetliki's lantern bar (a `ProgressBar` with rounded `StyleBoxFlat`s, its polygons' buffers freed at
each redraw) keeps it drawing every frame. Milestone 338 (decision 0495) fixes it.

## Checks

* `tools/fellow_agent/selftest.py` on lavapipe: 51 checks, none failed — the 29 earlier ones and 22 new
  (`test_project/scenes/counter.tscn`, a tiny game, and its `jump` action): a headless stepped game's values, taps, the
  game standing still between commands, half a second of game time to 0.02 s, an action held 15 ticks, an unknown
  action answered with the project's, statements with prints, an error at `<eval>:1`, set, tree and call, an edited
  script recompiled by `reload`, no screenshot headless, a stopped game gone, a 3D scene without a camera said so, a
  draft screenshot of a rendered game, `play` passing and a failing assert reported, the MCP server driving a game,
  `init --mcp`.
* The engine is unchanged: no regression suite run.

## Next

1. The first picture's pipelines: 8-26 s of lavapipe for a small game (and milestone 336's 85-94 s on a fresh GPU
   driver for the showcase) — fewer pipelines before the first frame (milestone 336's next step 2), measurable on
   lavapipe as a count and a time.
2. `render_loop_enabled = false` drawing anyway: a fix behind a setting, or upstream.
3. Sharing a prototype as a link (a web export; the Compatibility renderer there).

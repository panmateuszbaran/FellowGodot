# 0499 — A prototyping kit: a game written from code in a third of the lines

Status: **KEEP** (tools) · Branch `fellow/geometry` · `tools/fellow_agent/proto/` (`game.gd`, `proto.gd`,
`character.gd`, `follow_camera.gd`), `tools/fellow_agent/proto_example/`, `fellow_agent.py init --proto`,
`selftest.py`; `games/swietliki` rewritten on it · Check: `selftest.py` on lavapipe, Świetliki's and the example's
`play` steps

## Problem

The Three.js-against-FellowEngine comparison (the Project's `claude/prototyping_comparison_swietliki.md`, decision
0494) left one gap after milestone 337 closed the looking: the code. The same game, written by an agent from code, was
445 lines of HTML, CSS and JavaScript against 914 lines of GDScript (`games/swietliki/main.gd`, commit f76c22e05f).
What the GDScript spent its lines on was not the game: 160 on the HUD and the title and end screens (a `StyleBoxFlat`
per panel and button, theme overrides per label, a layout function for a phone's window), 72 on the player's capsule,
meshes and lantern, 56 on a heightfield's mesh and collider, 148 on scattered props (a `MultiMesh` and a collider per
copy, by hand), 55 on the environment, 25 on a camera that keeps out of tree crowns, and the title / play / end flow
with its keys. Three.js has no more of this built in than Godot; its version was shorter because a DOM overlay is a
few lines of HTML and CSS, and because JavaScript is terser.

## Change

`tools/fellow_agent/proto/`, GDScript a game builds on; `fellow_agent.py init --proto --project P` copies it into the
project's `res://proto/` (a copy: `res://` cannot reach outside a project, and a game keeps working as the kit
changes; `--force` updates it, a copy that differs is otherwise kept and reported).

* **`game.gd`**, the game's frame. A game extends it (`extends "res://proto/game.gd"`) and fills four hooks:
  `_setup()` once (the world, `player`, `camera`, the HUD on `ui`; `title`, `subtitle`, the buttons' texts),
  `_reset()` each round, `_play(dt)` each physics frame of play (the rules; `finish(win, heading, text)` ends the
  round), `_idle(dt)` on the title and end screens. It makes the title, end and pause screens, starts a round with the
  start action (Enter, a gamepad's Start) or a jump on the title, restarts with R, pauses with Esc (the scene tree
  paused; it and the UI go on, what the game adds under it pauses), turns `player`'s and `camera`'s control on only in
  play, hides `hud` on the title, and puts the camera behind the player on a reset. While the tree is paused — by the
  player or by `live` holding the game still for a screenshot — no rule runs.
* **`proto.gd`**, static builders (`const P = preload("res://proto/proto.gd")`; a preload, not a `class_name`: a project
  never opened in the editor has no global class cache), each adding what it makes to a parent and returning it:
  `input` (actions from key names, gamepad buttons and axes; `DEFAULT_INPUT`: move, jump, sprint, the camera's turn,
  start, restart, pause), `environment` (day, dusk, night — a sky shader with stars and a moon — or studio, its light
  the child "Sun"), `mat` (shorthands and any `StandardMaterial3D` property), `glow` (an additive billboard),
  `omni`, `burst` / `burst_at` (one-shot sparks), `terrain` (a height function and a colour function: a faceted mesh
  and a `HeightMapShape3D` collider), `water`, `box` / `cylinder` / `sphere` (solid or not), `cylinder_mesh` /
  `sphere_mesh`, `sample` (a candidate function called until it gave enough values; it may see those accepted so far)
  and `spaced`, `multimesh`, `solids` (a collider at each of a multimesh's copies, sized with it; on `LAYER_CAMERA` it
  blocks only the camera — tree crowns), `figure` (a capsule person), `Group` (things to collect: `touch(pos, r)`,
  `reset()`, `left()`), `theme` / `ui`, `hud` (a top bar of two panels, a flow container: on a window too narrow for
  both the right one goes under the left, no layout code), `label`, `bar`, `hearts`, `screen`.
* **`character.gd`** (`P.Character`): a third-person `CharacterBody3D` that walks, runs and jumps with the actions,
  relative to its camera's yaw, turning its `visual`; `speed_scale` (wading), `hit(from)` (knocked away and up, then
  blinking and safe for two seconds), `place(pos)`.
* **`follow_camera.gd`** (`P.FollowCamera`): behind and above its target at `yaw` (Q / E, the right stick), looking at
  its head, stands further back on a portrait window; a sphere cast from the head pulls it in front of what is between
  (the world's layer and `LAYER_CAMERA`), quickly in and slowly out; turns slowly by itself outside play.

`proto_example/` (81 lines: eight gems on a meadow, a minute to collect them) and its `tests/play.json` (title, walk,
pause, a gem, all gems, restart, time out) are the kit's example and the self-test's subject.
`AGENTS.project.md` (what `init` writes into a game) says how to use it.

## Measurements

**Świetliki rewritten on the kit** (`games/swietliki/main.gd`, the same game: its terrain, props, rules and numbers;
the scattering's random sequence differs, so the trees and rocks stand elsewhere):

| | lines | lines of code (no blank lines, no comments) | characters |
|---|---|---|---|
| Three.js (one HTML file, the comparison's) | 445 | | |
| GDScript by hand (commit f76c22e05f) | 914 | 832 | 29 631 |
| **GDScript on the kit** | **302** | **255** | **11 906** |

It gained a pause screen, a gamepad, and a camera that keeps out of the platforms and posts too (the hand-written one
knew only the tree crowns). Its play steps (`tests/play.json`: the same checks, four names changed — `flies` is a
`Group`, `camera.yaw`, `end_screen`, `hud.right_panel`) pass: headless 0.9, 0.95 s (as before the kit: 0.9 s); a
draft with 8 screenshots 31.2, 33.5 s on lavapipe (before: 36.7, 37.1 s; the first run after the change 41.7 s, its new
shaders compiled); every picture looked at (the title, walking, a
firefly taken, the platform, a wisp's hit, the win, the loss, the phone's window with the lantern's panel under the
counter). `tests/play_test.gd` (the hand-written test of milestone 337) passes too, headless.

**The example**: `check` without an error or warning; its play steps headless 0.6 s, a draft with 5 screenshots 20 s.

The day preset was tuned by looking (live, on the example): its sky's ground (dark brown by default) showed as a band
past a small terrain's edge, and the terrain's colours were taken as linear (a vertex colour's default) — they now
read as any other `Color` in Godot (sRGB; Świetliki, whose colours were chosen as linear values, converts them).

`selftest.py`: 55 checks, none failed — milestone 337's 51 and four new (`init --proto` writes the four files, again
it leaves them alone; the example checked and played). 2 min 4 s on lavapipe.

## Rejected

* **A `class_name` for the kit** (`Proto.terrain(...)`): a project run without having been opened in the editor (an
  agent's, a cloned repository's) has no `.godot/global_script_class_cache.cfg`, and the name is unknown. A preload by
  path works everywhere.
* **Engine nodes in C++** for the character, the camera and the HUD: an agent reads and changes the kit's GDScript
  (a game wants its own camera rules soon), and the kit needs no engine build.
* **A camera rule per obstacle** (the hand-written Świetliki's: tree crowns as cylinders it measured itself): a sphere
  cast against the colliders and a layer of camera-only colliders does the same for anything a game builds.
* **A HUD laid out in code** on a resize (`_layout()`): a flow container with an expanding gap puts the right panel at
  the right edge or, on a narrow window, under the left one.

## Next

* A prototype shared as a link (a web export of the Compatibility renderer, published as an artifact): what the
  Three.js version had and FellowEngine's has not.
* More of the kit as games need it: a first-person controller, a top-down camera, enemies that wander and chase,
  sounds.

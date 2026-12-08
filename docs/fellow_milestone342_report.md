# FellowEngine — milestone 342 report (a game from code in a third of the lines; thin walls on the RTX)

Status: **FINAL** (2026-12-08). Branch `fellow/geometry`. Decision 0499 (tools); decision 0497 measured on the RTX and
turned on in the showcase. lavapipe in the cloud container (2 vCPUs); the RTX 5070 Ti laptop (jobs m342a, m342b).

## What

**A prototyping kit** (decision 0499). After milestone 337 gave an agent a running game to drive, the comparison with
Three.js had one gap left: the same game was 445 lines of HTML and JavaScript against 914 of GDScript, most of them not
the game — the HUD and screens, a heightfield and its collider, a multimesh and a collider per copy, a character, a
camera that keeps out of the trees, the title / play / end flow. `tools/fellow_agent/proto/` is that part, written
once: `game.gd` (a game extends it and fills `_setup`, `_reset`, `_play`: title, end and pause screens, restart, the
input actions with a gamepad), `proto.gd` (an environment preset, materials, glows, sparks, terrain from a height
function, solid shapes, scattering, multimeshes with colliders, things to collect, a HUD that stacks on a phone's
window, screens), a third-person character and a follow camera pulled in front of walls by a sphere cast.
`fellow_agent.py init --proto` copies it into a project. Świetliki, rewritten on it, is 302 lines; its play steps pass.

**Decision 0497 on the RTX**: the screen gather's hit lit cell by cell had been measured on lavapipe only. On the RTX it
does the same against the path tracer, costs 0.02-0.05 ms of the gather's pass at 1080p, and leaves the showcase's
osteria as it was; the showcase turns it on.

## Measured

| Świetliki | lines | lines of code | characters |
|---|---|---|---|
| Three.js (the comparison's) | 445 | | |
| GDScript by hand | 914 | 832 | 29 631 |
| **on the kit** | **302** | **255** | **11 906** |

* The same play steps (four names changed) headless 0.9, 0.95 s (as before); a draft with 8 screenshots 31.2, 33.5 s
  (before: 36.7, 37.1 s). Every picture looked at; on a 390 × 780 window the lantern's panel goes under the counter.
* The kit's example (`tools/fellow_agent/proto_example/`, 81 lines: eight gems in a minute on a meadow): `check`
  clean, its play steps (title, walk, pause, a gem, all of them, restart, time out) headless 0.6 s, a draft 20 s.
* The day preset tuned by looking (live): the sky's ground no dark band past a terrain's edge; vertex colours as sRGB.

| decision 0497 on the RTX | as before | per cell |
|---|---|---|
| GI Rooms' doorway room against the path tracer (1280 × 720) | +1.66 / 1.67 stops | **+0.69 / 0.71** |
| GI Rooms (mean error); GI Lab; GI Arcade | 0.86; 0.10; 0.31 | **0.50**; 0.09; 0.32 |
| the gather's pass at 1080p: GI Rooms, GI Lab, GI Arcade | 0.478, 0.451, 0.430 ms | 0.512, 0.471, 0.464 ms |
| the showcase's demo: the gather's pass (13 shots); the GPU's median frame | 0.520 ms; 8.08, 8.20 ms | 0.553 ms; 8.19, 8.20 ms |
| the osteria by day, inside and through the door | | alike (within the fire's flicker) |

## Checks

* `tools/fellow_agent/selftest.py`: 55 checks, none failed (the 51 of milestone 337 and four of the kit's: `init
  --proto` writes it and leaves an identical copy alone; the example checked and played), 2 min 4 s on lavapipe.
* Świetliki's `tests/play.json` and `tests/play_test.gd` pass on the rewrite; the example's `tests/play.json` passes.
* No engine code changed in this milestone (the kit is GDScript; the showcase's change is a setting of decision 0497,
  checked on the RTX above): the image regression suite was not rerun.

## Next

1. **A first start that answers** (milestone 336's next step, under way as decision 0500 on `wip/m343`):
   `frame/skip_uncompiled_draws` — a draw whose ubershader is not compiled yet is left out of the frame instead of
   waited for, the surfaces' speculative ubershaders held and compiled a few at a time with a draw's own first, the
   compilations pending in the statistics for a loading screen. On lavapipe Świetliki's first frame 8.0-9.2 s → 2.1 s
   (the picture complete later there: lavapipe draws on the same two cores that compile); job m343a measures the
   showcase on the RTX with a fresh driver cache.
2. A prototype shared as a link: a web export published as an artifact.
3. More of the kit as games need it: a first-person controller, a top-down camera, enemies that wander and chase.

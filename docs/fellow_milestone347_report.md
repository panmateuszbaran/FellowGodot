# FellowEngine — milestone 347 report (the kit's sound and weight)

Status: **FINAL** (2026-12-08). Branch `fellow/geometry`. Decision 0504 (tools). lavapipe in the cloud container
(2 vCPUs); no GPU.

## What

* **Sound from code.** A game written by an agent has no files, so the kit's games were silent. `proto/sfx.gd`
  synthesizes effects as 8-bit games did — square (any duty), saw, triangle, sine or pitched noise; pitch slides,
  notes in turn, vibrato, a sliding low-pass, an envelope with punch — into an AudioStreamWAV, cached. Eleven presets
  (coin, jump, hit, explosion, blip, powerup, laser, alarm, step, win, lose) or a game's own spec; `P.sound(self,
  "coin").play()`, positional with `at`.
* **The character's weight.** The kit's character was stock Godot's body: stopped by any step over about 11 cm and by a
  crate as by a wall. It now uses FellowEngine's own (decisions 0311, 0312): steps up to 0.3 m, rigid bodies pushed
  with up to 450 N, its 70 kg on what it stands on; `jumped` and `landed` signals; the enemies climb steps; the
  first-person camera eases a step out. `P.crate()` makes a box to push.
* **The arena** gains a dais, a pile of crates, and sounds: coins, hits, the view switch, jumps, winning, losing, and an
  alarm from each guard that spots the player.

## Measured

* Each preset 0.07-1.04 s, made in 1.2-16 ms; every one starts and ends at zero with no DC (the quarter-duty jump's
  spectrum peaked at 0 Hz before the DC blocker). The spectrograms show each doing what it should (the coin's fifth at
  70 ms, the alarm's two tones, the win's arpeggio up, the lose's down, the explosion darkening).
* The arena recorded by Movie Maker: the coin, hit and win in Godot's mix at the frames they were played.
* With the kit's settings the character walks up the 0.25 m dais and pushes the pile 0.47 m or more in 1.5 s; with
  stock's it stops at the dais's edge and the crates do not move. The arena's 51 play steps pass headless in 1.03 s.

## Checks

* `tools/fellow_agent/selftest.py`: 57 checks, none failed.
* No engine code changed: the image regression suite was not rerun.

## Next

1. A prototype shared as a link (a web export as an artifact): it needs Emscripten in the cloud container (a download
   of several hundred megabytes, not yet approved).
2. The RTX: milestone 344's lazy shader compile with a pool of 24 threads; the showcase's first start.

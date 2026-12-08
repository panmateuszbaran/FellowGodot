# 0504 — The kit's sound made from code, and its character's weight

Status: **KEEP** (tools) · Branch `fellow/geometry` · `tools/fellow_agent/proto/` (`sfx.gd`; `proto.gd`'s `sound()`
and `crate()`; `character.gd`'s steps, pushes and signals; `first_person_camera.gd`'s step easing; `enemy.gd`'s
steps), `tools/fellow_agent/proto_arena/` · Check: `selftest.py` on lavapipe, the arena's `play` steps with the kit's
settings and with stock's, every preset's samples measured and drawn, the arena's mix recorded by Movie Maker

## Problem

A game written from code has no files, so the kit's games were silent: a sound needs a recording, and an agent in the
cloud has none to give. And the kit's character was stock Godot's CharacterBody3D, which stops at any step over
about 11 cm (its capsule's rounded bottom) and at a crate as at a wall — though FellowEngine's own body has had a step
height (decision 0311) and pushes (decision 0312) since milestones 169-170.

## Change

* `sfx.gd`: effects synthesized as an 8-bit game's were — an oscillator (square of any duty, saw, triangle, sine, or
  noise pitched by its frequency as sfxr's), a pitch slide in octaves a second, notes in turn, vibrato, a one-pole
  low-pass sliding with time, an attack / sustain (with punch) / decay envelope — into a 16-bit AudioStreamWAV at
  22 050 Hz, normalized, a DC blocker after (a square of uneven duty is not centred), the last 4 ms faded; cached per
  preset and seed. Eleven presets (coin, jump, hit, explosion, blip, powerup, laser, alarm, step, win, lose) or a
  game's own spec. `P.sound(parent, sound, volume_db, at)`: an AudioStreamPlayer, or a positional one under `at`.
* `P.Character` sets FellowEngine's `floor_step_height` (0.3 m), `rigid_push_force` (450 N) and
  `rigid_standing_mass` (70 kg) when the body has them (on another engine it walks as stock's); signals `jumped` and
  `landed(speed)` for the game's sounds. `P.Enemy` climbs steps too. The first-person camera eases a step out
  (`get_last_step()`) instead of jumping 0.3 m with it.
* `P.crate(parent, center, size, mass)`: a RigidBody3D box.
* The arena: a dais one step (0.25 m) high, a pile of three 12 kg crates, sounds for coins, hits, the view switch, a
  jump, winning and losing, and an alarm from each guard that spots the player (positional).

## Measurements

* The presets: 0.07-1.04 s long, made in 1.2-16 ms each (79 ms all eleven, then 7 µs from the cache); every one starts
  and ends at zero, its mean 0.0000-0.0005 (before the DC blocker the quarter-duty jump's spectrum peaked at 0 Hz),
  its peak the volume asked. Their spectrograms show what each should: the coin's 988 Hz jumping a fifth to 1 480 Hz
  at 70 ms, the jump and the powerup rising (the powerup's vibrato), the laser falling, the alarm's two tones, the
  win's C-E-G-C up and the lose's down, the explosion's noise darkening as its low-pass slides.
* Through Godot's mixer (the arena under Movie Maker, 48 kHz): the coin, hit and win at the frames they were played
  (onsets at frames 9, 24, 39 of 10, 25, 40 asked), the coin's loudest at 1 479 Hz, the win's at 1 052 Hz (its last C).
* The arena's steps (51 now) with the kit's settings: up the dais (y 0.25) and the pile pushed 0.47 m and more in 1.5 s;
  with the three set to 0 (stock's), the character stops at the dais's edge (y 0.001) and the crate does not move
  (x 4.000). Headless 1.03 s, twice.

## Checks

* `selftest.py`: 57 checks, none failed (the kit's file list with `sfx.gd`; both examples played on the changed
  character), on lavapipe.
* No engine code changed: the image regression suite was not rerun.

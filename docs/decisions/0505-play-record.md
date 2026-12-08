# 0505 — A play recorded as a video, with its sound

Status: **KEEP** (tools) · Branch `fellow/geometry` · `tools/fellow_agent/fellow_live.py` (`play --record`,
`start(movie=)`, `encode_movie()`, `stop(wait=)`), `selftest.py` · Check: `selftest.py` on lavapipe; the arena's play
recorded, its frames and sound taken back out of the MP4 and looked at

## Problem

An agent working in the cloud shows its game in screenshots; the owner could not see it move, nor hear the sounds of
decision 0504. The comparison with Three.js (the Project's `claude/prototyping_comparison_swietliki.md`) had one gap
left, sharing: a web export would make a prototype playable from a link, but its template needs Emscripten, which the
cloud container has not (a download not yet approved). A video can be watched anywhere, phone included, and needs
nothing the container lacks: Godot's Movie Maker writes frames and sound, and ffmpeg is there.

## Change

`fellow_agent.py play --record play.mp4` (and `fellow_live.start(movie=<dir>)`): the game is started with Godot's
`--write-movie <dir>/frame.png` and drawn every frame. Movie Maker writes each frame the main loop draws and the sound
the mixer made for exactly that frame (its fixed frame rate is the play's `--fps`). A stepped game advances only while
a step asks for time, and between steps its main loop waits inside a frame — so the time an agent takes between steps
leaves no frames, and the video runs at the game's own speed. After the steps the game is quit and waited for (up to
120 s: Movie Maker finishes the sound file on exit), then ffmpeg encodes the frames and `frame.wav` as H.264 and AAC,
scaled back to `--size` (Movie Maker writes the project's viewport size whatever the window's), and the frames are
deleted. The report gains `video` (path, frames, seconds, bytes, sound). Without ffmpeg the frames and the sound are
left for another tool, and the report says so.

Waiting for the engine to exit checks `/proc` for a zombie on Linux and `tasklist` on Windows (`os.kill(pid, 0)`
terminates a process there).

## Measurements

| the arena's play (51 steps), `--draft --fps 30`, lavapipe | frames | video | made in |
|---|---|---|---|
| 640 × 360 | 699 (23.3 s) | 1.4 MB | 1 min 56 s (the play without a video: 17 s as a draft with 9 screenshots) |

* Taken back out of the 640 × 360 video: frames at 1.5-22.5 s show the play's moments (the dais, the chase by the
  wall with the hearts going, the coins collected); its sound is loud in the tenths where a step made one (the view's
  blip, the hits, the coins, the win's jingle to the end).
* The selftest's recording (the first example, 320 × 180, 43 frames with sound) in a few seconds besides the engine's
  start.

## Checks

* `selftest.py`: 58 checks, none failed (the recording's check: at least 40 frames, sound, an MP4).
* No engine code changed: the image regression suite was not rerun.

## Next

* The MCP server's `game_start` / `game_stop` with a recording.
* A prototype playable from a link (a web export): Emscripten in the container, waiting for the owner's yes.

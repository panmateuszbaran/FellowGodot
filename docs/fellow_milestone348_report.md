# FellowEngine — milestone 348 report (a play recorded as a video)

Status: **FINAL** (2026-12-08). Branch `fellow/geometry`. Decision 0505 (tools). lavapipe in the cloud container
(2 vCPUs); no GPU.

## What

`fellow_agent.py play --record play.mp4`: the steps of a play (keys, waits, evals, asserts) played as before, and the
whole of it recorded with its sound. Godot's Movie Maker writes every frame the game draws and the sound mixed for
exactly that frame; a stepped game advances only while a step asks for time, so the agent's own thinking between steps
leaves no frames and the video runs at the game's speed. ffmpeg makes an H.264 and AAC MP4 of the window's size.

It is the part of sharing that the cloud container can do now: a prototype the owner can watch and hear on a phone,
made by the agent from the same steps that test it. Playing it from a link (a web export) still needs Emscripten.

## Measured

* The arena's 51 steps at 640 × 360, `--draft --fps 30`: 699 frames, 23.3 s, 1.4 MB, recorded in 1 min 56 s.
* Taken back out of the video: frames at 1.5-22.5 s show the play's moments; the sound is loud where the steps made
  one (the view's blip, the hits, the coins, the win's jingle).

## Checks

* `tools/fellow_agent/selftest.py`: 58 checks, none failed (a recording of the first example: 43 frames with sound).
* No engine code changed: the image regression suite was not rerun.

## Next

1. A prototype playable from a link (a web export as an artifact): Emscripten in the container, waiting for the
   owner's yes.
2. The MCP server's game sessions recorded too.
3. The RTX: milestone 344's lazy shader compile with a pool of 24 threads.

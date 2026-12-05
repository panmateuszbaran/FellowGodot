# FellowEngine — milestone 323 report (milestones 314-324 on the RTX)

Status: **FINAL** (2026-12-05). Branch `fellow/geometry`. Decision 0475; RTX timings added to decisions 0465-0469,
0471, 0473, 0474, 0476. The GPU in use again (the owner, after the laptop's Windows updates).

Milestones 314-322 ran in the cloud without the RTX. Job m323a built this branch (with milestone 324) on the laptop
and timed it in the showcase's osteria against job m313a's build.

## The job

`climb_look --program=osteria` at 1920 × 1080, 600 frames after 240, four runs of each arm interleaved; each build's
first run left out (its pipelines compiled: the new build's first run 22 ms a frame). The mean GPU time a frame and the
render thread's CPU time, runs 1-3:

| arm | build | GPU ms | render thread ms | local maps' update |
|---|---|---|---|---|
| inside, through the atlas | m313a | 9.41 | 3.53 | — |
| inside, through the atlas | this | 9.40 | 3.55 | — |
| inside, through the local virtual maps | m313a | 12.01 | 4.48 | 352-428 µs |
| inside, through the local virtual maps | this | **11.38** | **4.17** | **77-115 µs** |
| inside, the six lights with IES profiles (`--ies=all`) | this | 9.54 | 3.57 | — |
| the same, the fog's and the GI's projectors off | this | 9.51 | 3.72 | — |
| inside, the chandelier's projector a SubViewport (`--light_fn=1`) | this | 9.36 | 3.69 | — |
| from the door by day | m313a | 9.29 | 3.83 | — |
| from the door by day | this | 9.45 | 3.69 | — |
| from the door, the sun's drifting clouds (`--sun_function=1`) | this | 9.59 | 3.66 | — |
| the same, the fog's light function off | this | 9.60 | 3.81 | — |

* **Decision 0465** (half the local maps' soft filter taps under TAA): −0.63 ms on the GPU; status KEEP.
* **Decision 0466** (the local maps on the render thread): the update a quarter, the render thread −0.31 ms.
* **Milestones 315-324 unused**: through the atlas the two builds within 0.01 ms.
* **Their costs used**: the profiled lights, the SubViewport projector and the sun's light function each within the
  measure's floor — the door's frame, the same in both builds, 9.29 and 9.45 ms.
* The local maps are still 2.0 ms over the atlas in the osteria (their shadow passes).

## The frames

The osteria inside by day and by night with its lights' profiles: the chandelier's hood and ceiling a little darker (its
profile a little weaker up and down), each candle's pool on its table darker under the candle (its holder's shade); with
the chandelier's flicker drawn by a SubViewport the room's light moves with it. From the door with the sun's clouds: the
arch's stone in a cloud's shade. No errors in any run.

## Also

* **Decision 0475**: writing climb_look's lights showed `Parameter "t" is null` when a light's projector was replaced
  and only the light held the old texture (stock Godot: Light3D lets go of the texture first, freeing it takes it out
  of the atlas). The light storage takes a texture out of its atlas only when it still exists, as decals do. The same
  pictures; the suite 70 of 70.
* climb_look's `--ies=chandelier|all`, `--light_fn=1`, `--sun_function=1` (through ClassDB: the script runs on older
  builds for an A/B).

## Next

1. Milestone 325's kept blur textures for a screen's light (decision 0477) on the RTX.
2. The local maps' shadow passes (2.0 ms over the atlas in the osteria).
3. Areas not worked on since m293: GI's thin geometry and small rooms, hair as strands by default, vegetation near the
   camera.

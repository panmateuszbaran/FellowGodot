# FellowEngine — milestone 457 report (motion warping: one clip, any ledge)

Status: **FINAL** (2026-12-17). Branch `fellow/geometry`. Decision 0615. The cloud container; no GPU.

## What

Motion warping lets two climbing clips, a low one and a high one, serve ledges of every height: the clip's root
motion is bent so that the hands land on the edge the game found, at the moment the clip has them there. FellowEngine's
traversal scaled a mantle clip's whole root motion onto the ledge, from its first frame to its last, so the hands met
the edge only by chance (decision 0180 had left the contact's timing for later).

**The change (decision 0615):** `FellowMotionWarp3D`, a node beside the character.

* It moves the body by the root motion of the clip an `AnimationPlayer` plays.
* Windows are marked on the clip with markers (`ledge_start`, `ledge_end`); the game gives each window a target,
  `set_target("ledge", position)`.
* Within a window, each step, the rest of the clip's way is mapped onto the rest of the way to the target: its rise
  scaled, its way across turned and scaled. The window's end puts the body on the target. A target that moves (a
  ledge on a lift) is followed. Outside the windows the motion is the clip's.
* Two habits of the stock player needed care. Stopping at a clip's end, it clears the last step's root motion before
  it reports the step; the node takes that step from the clip. Its time adds its steps up (27 steps of 1/30 s come to
  0.8999999 s), so a step within 10 µs of a window's end ends it.

## Measurements

A climb clip made for a 1.9 m ledge, the window from the jump (0.4 s) to the hands' contact (0.9 s), played onto other
ledges (`benchmarks/project/bench/motion_warp_check.gd`, 60 steps a second):

| lane | at the window's end, off the target | at the end, off the top | peak rise |
|---|---:|---:|---:|
| the clip as authored | — | 0 mm (1.9 m) | 3.5 m/s |
| a 0.75 m ledge | 0.000 mm | 0.000 mm | 0.82 m/s |
| 1.5 m | 0.000 mm | 0.000 mm | 2.57 m/s |
| 2.5 m | 0.000 mm | 0.001 mm | 4.9 m/s |
| 1.9 m, 1.2 m ahead (0.75 m in the clip) | 0.000 mm | 0.000 mm | 3.5 m/s |
| 2.2 m, the body turned 90° | 0.000 mm | 0.000 mm | 4.2 m/s |
| 1.5 m, the ledge rising 0.3 m mid-jump | 0.000 mm | 0.000 mm | 2.96 m/s |
| 1.5 m, a bone in centimetres, the skeleton at 0.01 | 0.000 mm | 0.000 mm | 2.57 m/s |

Before the window every lane moves as the clip (within 0.004 mm). The same at 24, 30, 50 and 144 steps a second.

The regression suite with the release template (the node in no scene): 338 of 340 scenes identical to their goldens;
`gi_cover` 1 level off in 0.08 % of its pixels, and under `sdfgi_gather` in 0.09 % (its release picture in
0.64 %): SDFGI's known variation.

## Next

* `FellowTraversal3D`'s mantles warped by windows: a clip's `hands` window put on the ledge found, with the hands' IK
  from the contact on.
* Turning towards the target (Unreal's orientation warp), for clips that need it.

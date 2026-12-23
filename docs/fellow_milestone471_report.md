# Milestone 471 — a first start in its own colours, and moving

23 December 2026 · decisions 0627, 0628

## What changed

* **Plain light** (0627, with `skip_uncompiled_draws`): while a material's lit shader compiles, the material is drawn by
  its own code with the ambient and directional light only. The grey of milestone 470 is left for the first seconds.
* **The waiting thread helps** (0628, always on): a frame that waits for a group of tasks runs those no worker has
  started. Before, 24 workers busy compiling held physics and cloth, and the second frame came 5 s after the first.

## Measured

The exported showcase, cold starts, RTX 5070 Ti Laptop, 1920x1080:

* Second frame after the first: 5.3 s (with physics and culling helped only) → 0.20 s, medians of eight and ten starts.
* The square has textured walls and paving 4 s after the first frame, its people their colours after 10 s. The
  valley's ground is there from the first second.
* Everything compiled after 73.6 s in one start followed to its end; 113-119 s in milestone 470's.

The regression suite with the release template, on a build with decisions 0626 to 0628: 339 of 340 scenes identical;
`gi_cover` 1 level off on 0.08 % of its pixels in one of its two builds, SDFGI's known variation.

This corrects milestone 469: its 8.6 s was the time to a still picture. The game moved after 15.5 s then; now after
11.9 s, median of ten starts.

## Left

* The square's first picture is white for one to two seconds: the exposure has not settled.
* The valley's grass and trees come after about 15 s. Likely their cells' low-priority tasks wait
  behind the compiling ones; not measured yet.
* Shadows come with the lit shaders, after 14-40 s.

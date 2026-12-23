# FellowEngine — milestone 469 report (a first start's first frame)

Status: **FINAL** (2026-12-23). Branch `fellow/geometry`. Decisions 0624, 0625. The RTX 5070 Ti Laptop (jobs
m469a-m469g) and the cloud container.

## What

Milestone 468 left a cold first frame of about 15 s with `skip_uncompiled_draws` on. Two things held it:

* **The effects' own pipelines.** Global illumination, smoke, clouds, antialiasing and others compile 135 compute
  pipelines when a frame first needs them, one after another on the render thread. The worker threads now compile them
  together; a frame waits only for one it is about to use.
* **One pipeline of the 2D overlay.** With the first part done, the hitch sampler showed the frame standing still for
  about 7 s: the 2D renderer waited for a pipeline that waited for a free worker thread. The waiting thread now
  compiles such a pipeline itself.

## Measurements

The exported showcase, cold starts at 1920x1080, seconds to the first frame, medians of five:

| | first frame |
|---|---:|
| before | 14.9 |
| the effects' pipelines together | 14.6 |
| the waiting thread compiles | 12.1 |
| **both** | **8.6** |

* The final build again: 14.1 before, 8.6 after.
* **Correction (the same evening):** the second frame then took 6.1-7.6 s, against 0.3-1.5 s before, so the third came
  no sooner (15.5 s against 14.9). The gain above is a still picture, not a moving game. Milestone 471
  (decision 0628) removed that wait: the third frame comes after 11.9 s.
* Without `skip_uncompiled_draws` (the default) they gained nothing and some starts came later, so they act only with
  it.
* The regression suite with the release template: 339 of 340 scenes identical; `gi_cover` 1 level off on 0.08 % of its
  pixels, SDFGI's known variation.

## Found, not explained

* One of about 40 exits during a first start took 73 s; twelve more tries did not repeat it.

## Next

* With `skip_uncompiled_draws` a player first sees boots and windows in the air: the walls and the ground come after
  20-40 s. Milestone 470 draws what is missing in grey, milestone 471 with its own textures and a plain light.

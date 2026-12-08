# FellowEngine — milestone 351 report (a first start that answers on the Mobile renderer)

Status: **FINAL** (2026-12-08). Branch `fellow/geometry`. Decision 0508 (an option, off). lavapipe in the cloud
container (2 vCPUs); no GPU.

## What

Decision 0500 (milestone 343) let a first start answer on Forward+: on a GPU driver that has not cached the game's
pipelines, a draw whose ubershader is not compiled is left out of the frame instead of waited for, and the ubershaders
asked for as a scene is set up are fed to the worker threads a few at a time. Its next steps named the Mobile renderer
— Android's, and a phone game's on the desktop. `rendering/fellow/frame/skip_uncompiled_draws` now does the same there:
the Mobile renderer's draws leave out what has no compiled ubershader (asking for it ahead of the held ones), the
surfaces' ubershaders are held, and its queue is fed as Forward+'s is.

## Measured

Świetliki on the Mobile renderer, lavapipe, four worker threads (on two cores), every pipeline compiled from nothing:

| | the first frame | nothing left out from |
|---|---|---|
| as before | 4.87, 2.11 s | the first frame |
| **left out** | **0.31, 0.34 s** | 15.07, 12.08 s |

As decision 0500 found on lavapipe, the picture completes later there (the held compilations share the two cores that
draw); on a GPU the first frame comes without the wait for every ubershader. A static scene's sixtieth frame identical
with and without.

## Checks

* The image regression suite with the editor build and the release template (the setting off): 71 of 71 as their goldens (`gi_cover` within its known one level), the template's pictures as the editor's.
* Decision 0507 on the Mobile renderer (milestone 350, on by default; the suite has no Mobile group): nine of the
  suite's scenes rendered on Mobile with it on and off — every one identical.

## Next

1. A loading screen that waits for the counts (`pipelines_compiling`, `pipelines_held`), in the showcase and the kit.
2. The RTX: decisions 0501 and 0507 measured where they are meant for.

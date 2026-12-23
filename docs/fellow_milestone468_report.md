# FellowEngine — milestone 468 report (a player's first start: quitting, and the shaders scripts make)

Status: **FINAL** (2026-12-23). Branch `fellow/geometry`. Decisions 0622, 0623. The cloud container and the RTX 5070 Ti
Laptop (jobs m468a-m468f).

## What

The work began as a measurement of what decision 0609's baker hook gives a player's first start on the RTX. Some of
the runs never ended, which turned out to matter more.

* **A game that quits while its pipelines compile now ends.** It used to compile everything still queued first, and
  sometimes hung for ever with no window. The hang is a fault of stock Godot 4.7.2: its thread pool, at the exit, waits
  for threads that nothing wakes. Twelve low-priority tasks and `quit()` reproduce it every time.
* **Shaders made in scripts can be baked without a hook.** Play the game once with `rendering/fellow/pipelines/record`
  on; the next export with the shader baker bakes every shader that run made and the export did not hold.
* **Two faults in replaying recorded pipelines fixed.** Some failed at load and their materials could stay undrawn; and
  all of them, queued at once, stood in front of what the first frame needed.

## Measurements

The exported showcase, every start cold (empty user folder and driver cache), 1920x1080:

| | before | after |
|---|---:|---:|
| quit 35 s into the first start: never ended | 5 of 13 | 0 of 35 |
| start to end of the others | 109-114 s | 43-49 s |
| shader variants compiled in the game | 160 | 9 |
| first frame, `skip_uncompiled_draws` on (median of 5) | 17.5 s | 15.2 s |
| first frame, option off, the default (median of 3) | 100.6 s | 94.4 s |

* Decision 0609's hook, five starts each with the option on: 15.3 s without, 13.6 s with.
* The first frame is still long. Two parts are left: the driver compiling the materials' pipelines, and the render
  thread compiling 135 compute pipelines of the effects one after another (about 6 s; milestone 469).
* The regression suite with the release template: 339 of 340 scenes identical; `gi_cover` 1 level off on 0.08 % of
  its pixels, SDFGI's known variation. Its second half ran on a build that also had milestone 469's first change.

## Found, not fixed

* A first start waits about 100 s for its first frame with the default settings; `skip_uncompiled_draws` brings that to
  about 15 s, at the price of objects appearing over the first minutes. It stays off by default, as decided in 0500.
* What the nine remaining variants are was not looked into.

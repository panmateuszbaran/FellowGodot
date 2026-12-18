# FellowEngine — milestone 463 report (the health on the RTX after milestones 446-462)

Status: **FINAL** (2026-12-18). Branch `fellow/geometry`. No decision (a measurement, no change). The RTX 5070 Ti
laptop, job m463a: milestone 460's release template (no engine change since), wt-fellow at a071acdb9b.

## What

Seventeen milestones since the last long play on a GPU: the people's materials, eyes and hair, motion warping and
the traversal's windows. Two runs on the RTX at 1920 × 1080 check that nothing leaks, hitches or errs:

* **Slice Lab's soak**, 30 minutes (`run_soak.py`: the weather's whole cycle twice, the fire, the day).
* **The showcase's rooftops demo**, five minutes of it, every frame drawn (`climb_look.gd --demo --perf=1`, a fixed
  game step of 1/60 s).

## Slice Lab, 30 minutes

| | result |
|---|---|
| frame time, mean (fps); 99th, 99.9th percentile; longest | 4.67 ms (214); 9.22, 9.94 ms; 24.3 ms |
| hitches (twice the recent median and 10 ms over it) | 9, 0.31 a minute; 1 while compiling a pipeline |
| pipelines compiled after the minute's warm-up | 85, all specializations |
| video memory, start → end | 393 → 394 MB |
| objects, nodes, orphan nodes, resources | +6, +2, 0, 0 |
| the process's memory (from outside), start → end | 3 729 → 2 856 MB (falls in the first two minutes, then stays) |
| the GPU's memory in use | 4 763 → 4 751 MB |
| engine errors | one at start: "Could not load global script cache" (the bench project run by a template) |

The nine hitches are 16-24 ms frames, eight without a pipeline compiled, the GPU's time normal (3-8 ms). Milestone
55's hour had 25 hitches (0.42 a minute) and milestone 61's 20 minutes 10. Per weather the mean frame is 4.0 ms (the
storm) to 5.6 ms (snow). The slice has grown since milestone 55 (3.97 ms then: terrain, foliage, more effects).

## The rooftops demo, five minutes

| | |
|---|---|
| GPU, mean (median; 95th percentile) | 8.17 ms (7.47; 10.41) |
| render thread's CPU, mean (median) | 4.38 ms (3.27) |
| the wall clock's frame, mean (median; 95th percentile) | 10.93 ms (9.80; 17.14) |
| draws, primitives a frame | 520, 3.09 million |
| engine errors | none |

The demo played its shots to the end (its log's "demo: done").

## Verdict

Healthy: no growth in memory or objects, no errors in play, hitches as rare as before.

## Next

* The eight hitches without a compilation (16-24 ms): the GPU's fence or the main thread, recorded with
  `--soak_fellow_stats=1` in a later soak.

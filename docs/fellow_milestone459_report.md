# FellowEngine — milestone 459 report (the jump onto a high ledge slowed)

Status: **FINAL** (2026-12-17). Branch `fellow/geometry`. Decision 0617. The cloud container; no GPU.

## What

Milestone 458 put the rooftops' mantles' hands on the edge at the moment the clip grips it, whatever the ledge's
height. It kept the clip's time. So onto a ledge higher than the clip's own, the jump to the edge was scaled up in the
same time: onto 2.3 m the body rose at up to 6.9 m/s, nearly twice as fast as a real jump that high (about 3.7 m/s).

**The change (decision 0617):** where the jump to the contact is scaled up by k, that part of the clip plays √k times
as long (at most twice). A jump's height goes as the square of its time, so its speed now grows by √k rather than k.
The pull-up after the contact keeps the clip's time. The pose follows the same slowed clip.

## Measurements

`showcase/tools/mantle_contact_check.gd`, the rooftops' clips:

| ledge | the jump's fastest rise, M458 → now | the mantle |
|---|---:|---:|
| 1.10 m (low clip) | 4.22 → 2.67 m/s | 0.62 → 0.68 s |
| 1.25 m (low) | 3.47 → 1.74 m/s | 0.62 → 0.75 s |
| 2.00 m (high clip) | 3.97 → 3.18 m/s | 1.12 → 1.17 s |
| 2.15 m (high) | 5.45 → 3.71 m/s | 1.12 → 1.22 s |
| 2.30 m (high) | 6.93 → 4.21 m/s | 1.12 → 1.27 s |

The hands still reach the edge at the clip's contact (within 24 mm of its height, 0.1 m of its holds). Ledges at or
below the clips' own heights are unchanged.

The regression suite with the release template: 339 of 340 scenes identical to their goldens (`traversal` among
them); `gi_cover` 1 level off in 0.08 % of its pixels: SDFGI's known variation.

## Next

* The vault's planted hand on the top, with a window of its own.
* The showcase's player filmed on the rooftops mantling ledges of several heights (on a GPU).

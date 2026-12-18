# 0617 — The jump to the contact slowed onto a higher ledge

Status: **KEEP** (the rooftops' marked mantle clips; clips without the marker as before) · Branch `fellow/geometry` ·
Code: `modules/fellow_animation/fellow_traversal_3d.{h,cpp}` · Check: `showcase/tools/mantle_contact_check.gd` (the
jump's own rise and the mantle's time added).

## Problem

Decision 0616 warps a mantle clip to its hands' contact with the edge, keeping the clip's time. Onto a ledge higher than
the clip's own, the rise to the contact is scaled up in the same time, and the body jumps faster. The rooftops' high
clip rises 0.26 m to its contact in 0.24 s, onto its 1.85 m ledge; onto 2.3 m it has to rise 0.71 m in those 0.24 s.
The fastest rise up to the contact (`mantle_contact_check.gd`):

| ledge | one scale over the clip | the window (0616) |
|---|---:|---:|
| 1.10 m (low clip) | 1.84 m/s | 4.22 m/s |
| 1.25 m (low) | 2.10 m/s | 3.47 m/s |
| 2.00 m (high clip) | 2.70 m/s | 3.97 m/s |
| 2.15 m (high) | 2.90 m/s | 5.45 m/s |
| 2.30 m (high) | 3.11 m/s | 6.93 m/s |

A jump that puts the body 0.71 m up leaves the ground at about 3.7 m/s (√(2 g h)); 6.9 m/s is nearly twice that.

## Change

* **The window's time stretched.** Where the rise to the contact is scaled up by k (the ledge higher than the clip's),
  that part of the clip is played √k times as long (at most twice): the height of a jump goes as the square of its
  time, so its speed goes up by √k, not by k. The mantle is longer by the window's share times (√k − 1); the clip's
  pull-up after the contact keeps its time. A rise scaled down (a lower ledge) keeps the clip's time.
* `_clip_share(progress)`: the clip's share at a share of the mantle's time. The path and the pose's hints (the clip's
  time, its root's offset, the hands' and feet's windows) all go by it, so the pose's windows stay where they were on
  the clip.

## Measurements

`mantle_contact_check.gd`, the rooftops' clips at walls of 0.9 to 2.3 m:

| ledge | the jump's fastest rise, 0616 → now | the mantle | hands to the holds at the contact |
|---|---:|---:|---:|
| 1.10 m (low clip) | 4.22 → 2.67 m/s | 0.62 → 0.68 s | 123 mm |
| 1.25 m (low) | 3.47 → 1.74 m/s | 0.62 → 0.75 s | 123 mm |
| 1.70, 1.85 m (high clip) | as before (1.01, 2.49 m/s) | 1.12 s | 96 mm |
| 2.00 m (high) | 3.97 → 3.18 m/s | 1.12 → 1.17 s | 96 mm |
| 2.15 m (high) | 5.45 → 3.71 m/s | 1.12 → 1.22 s | 97 mm |
| 2.30 m (high) | 6.93 → 4.21 m/s | 1.12 → 1.27 s | 96 mm |

The hands at the contact as with decision 0616 (within 24 mm of the edge's height where the ledge is above the clip's
pull-up). Ledges at or below the clips' own, unchanged. The fastest rise over the whole mantle onto 2.3 m: 4.21 m/s
(5.18 m/s with one scale over the clip, 6.93 with 0616's window).

The regression suite with the release template: 339 of 340 scenes identical (`traversal` among them;
`gi_cover`: SDFGI's known variation).

## Decision

Keep. The jump onto a high ledge as fast as a jump that high, the hands still on the edge when the clip grips it.

## Rejected

* **The whole clip slowed** (decision 0347's way for the climb up from a hang): the pull-up after the contact would
  slow too, at heights where it is the clip's own.
* **A lower ledge's window quickened** (√k under 1): a jump onto a low ledge is as quick as the clip's; nothing to mend.

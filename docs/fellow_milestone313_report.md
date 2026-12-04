# FellowEngine — milestone 313 report (contact shadows for omni and spot lights)

Status: **FINAL** (2026-12-04). Branch `fellow/geometry`. Decision 0464. Lavapipe in the cloud; the RTX 5070 Ti laptop
(job m313a).

The gap analysis after milestone 307 put contact shadows for local lights third, after their virtual shadow maps
(milestones 308-312). The sun has had them since milestone 18 (decision 0107).

* **The march, per light, in the colour pass** (decision 0464, `post/contact_shadows/local_lights`, off): every omni and
  spot light with shadows, where its shadow leaves light, multiplies it by decision 0107's march towards the light —
  the same length, steps and thickness as the sun's, cut to 0.9 of the distance to the light — against a copy of the
  depth pre-pass made after it (the opaque pass's own depth buffer is its attachment). The sun's march runs in a compute
  pass into one mask; a mask per local light would not scale, and the march has no side effects (milestone 312 found
  what an atomic costs the opaque pass), so it runs inline.
* **Lavapipe**: the regression suite's scenes with the option — `soft_lights` 479 pixels darker (the boxes' and the red
  ball's feet), `spot_shadows` 360 (the fence's slats and the poles' bases), `lights` 1; the lab's views with the atlas:
  each fence slat with a dark foot, the ball's contact with the floor. No lit face shadowed by itself.
* **RTX** (the osteria inside at 1080p, four runs interleaved): +0.6 ms through the atlas (9.1 → 9.7 on average) and
  through the virtual maps (11.8 → 12.4).

## Checks

* The image regression suite with the release template: 60 of 60 as their goldens; the new group `contact_local`
  blessed after a look at its three pictures against `base`'s.

## Not done

* The job's frames of the osteria with and without the contact shadows were saved but not looked at: the laptop's link
  dropped before they could be fetched (`benchmarks/results/raw/m313a_osteria/look` in the laptop's worktree).

## Next

1. The frames from job m313a.
2. The local maps' sized lights' filter: every other tap under a temporal filter (as decision 0410 for the sun; ready
   in the cloud, lavapipe with TAA: the lattice 1.28 → 1.25 levels from the 64-light reference, the fence 1.67 → 1.79),
   to be timed on the RTX. Sharing the blocker search by pixel quads (decision 0400's way) was tried and dropped: the
   fence's penumbrae speckled (2.29 → 3.58 levels from the reference).
3. The atlas left undrawn for lights the maps serve.

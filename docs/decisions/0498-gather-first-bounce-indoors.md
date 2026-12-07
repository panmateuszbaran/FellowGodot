# 0498 — The screen gather's first bounce indoors: four ways tried, none kept

Status: **REJECTED** (reverted; the last version on branch `wip/m341`) · Branch `fellow/geometry` · Tried as
`sdfgi/direct_shadow_softness`, `sdfgi/trace_pass_edges`, `sdfgi/hit_light_surface_cells`, `sdfgi/trace_graze` ·
Check: GI Rooms against the path tracer on lavapipe (one bounce and sixteen)

## Problem

Decision 0497 left GI Rooms' room lit only through a doorway +0.35 stops above the path tracer, and with the rooms'
shell thickened to 40 cm (no leak left through it) −1.26. The first bounce alone against the path tracer's one bounce
(session gi329_fb0's reference), with decisions 0480, 0483 and 0497: the doorway room −1.03 stops, the lit room −0.30
(with the 15 cm shell −0.51 and +0.16: the shell's leak hides the deficit). The open views agree (GI Lab outside:
0.00), so it is the rooms'. Where it is short (the ratio's map): the dark room's jamb, the back wall and the ceiling
near the doorway; the lit room's walls.

## Tried

Every arm the first bounce (`sdfgi_bounce_feedback` 0, the shell 40 cm) unless it says sixteen bounces (the shell 15 cm,
the feedback 1.0); bias / error in stops.

| | the doorway room | the lit room | the corridor | what it changes |
|---|---|---|---|---|
| decision 0497 (as before) | −1.03 / 1.16 | −0.30 / 0.41 | +1.22 / 1.37 | |
| 1. the direct light's shadow softness: not from the cell's own surface, or none | −1.03 / 1.16 | −0.30 / 0.41 | +1.22 / 1.37 | nothing: bit for bit the same pictures — the factor applies only to a shadow ray that hits, and a shadowed cell gets no light anyway |
| `sdfgi/trace_surface_bias` 0.5 (an existing setting) | −0.07 / 0.63 | −0.20 / 0.43 | +1.62 / 1.75 | rays half a cell deeper: through the 10 cm partition and the corridor's walls — right for the wrong reason |
| 0.25 | +1.82 / 1.83 | +0.36 / 0.66 | +1.81 / 1.94 | more of the same |
| 2. a ray passing a surface within a cell goes on (the field's gradient across the ray, larger a cell on) | −1.03 / 1.17 | −0.31 / 0.42 | +1.22 / 1.37 | nothing: not the doorway's jambs; sixteen bounces 0.43 → 0.43 |
| 3. a hit's light among the surface cells only (the empty cells in front hold none) | −0.96 / 1.10 | −0.25 / 0.38 | +1.23 / 1.38 | a little; sixteen bounces 0.43 → 0.45 (the doorway room +0.35 → +0.43) |
| 4. a ray at a shallow angle to a surface goes on within the bias (the field ahead falling by less than half a cell) | −0.97 / 1.10 | −0.28 / 0.40 | +1.25 / 1.39 | a little; sixteen bounces 0.43 → 0.47 (the doorway room +0.35 → +0.49); the closet's leak the same (0.0100) |

None reaches the deficit: the rays do not stop short of the doorway, and the light they read is not halved by the empty
cells. What the surface bias's sensitivity showed is the partition's 10 cm (the thick-shell experiment kept it), not the
doorway.

Two existing settings, for the record (the first bounce, the shell 40 cm):

| | the doorway room | the lit room | the corridor |
|---|---|---|---|
| denser screen probes (`screen_gather_tile` 8, `screen_gather_rays` 32) | −0.90 / 0.95 | −0.33 / 0.40 | +1.15 / 1.40 |
| no screen trace (`screen_gather_screen_trace` 0; 1.5 m as before) | −0.81 / 0.97 | −0.32 / 0.43 | −0.82 / 0.97 |

The probes' density is a tenth of the doorway room's deficit. The screen trace (decision 0434) moves the corridor's
first bounce by two stops (+1.22 with it, −0.82 without), which its sixteen bounces (−0.37) hide: a further thing to
look at.

## Next

The deficit's places — round the doorway in the dark room, the lit room's walls — are what sees the sun's patch through
an opening at a distance of a few cells. Before the rays: the patch's light as SDFGI's cells hold it (its cells against
the path tracer's floor, with SDFGI's own debug view), and the screen probes' density there (16-pixel tiles at
320 × 180: a jamb is a probe or two).

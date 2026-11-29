# 0415 — The off-screen dynamic casters' pages predicted too

Status: **REJECT** (taken out) · Branch `fellow/geometry` · Code (taken out): `servers/rendering/renderer_scene_cull.cpp`
(`_fellow_vsm_update`'s prediction), the setting `rendering/fellow/shadows/virtual/predict_offscreen` · Check:
`climb_look.gd` on the RTX (the square, the demo, the orbit; the square turned away for a second and back)

## Problem

Decision 0412 asks for the pages of the dynamic casters the camera has just begun to see. A caster out of the view
whose shadow falls in it — a person behind the camera under a low sun, a banner above the frame — is not among them:
on a view turned back to its shadow still waits for the pixels' requests.

## Tried

The dynamic casters out of the camera's cull whose boxes, drawn out 20 m along the light, meet the camera's frustum,
as fresh as decision 0412's (seen so for fewer than 4 frames, or after a cut): the pages under them on the levels of
the drawn-out box's depths. On the RTX (two rounds alternating):

| view | pages drawn a frame | shadow passes | wall clock |
|---|---|---|---|
| the square by day, without | 113.2 | 1.61-1.69 ms | 12.10 ms (one run 18.5: a hitch) |
| with | 112.9 | 1.53-1.81 ms | 11.97-12.80 ms |
| the demo, without | 143.1 | 0.90-0.93 ms | 10.82-10.91 ms |
| with | 147.8 | 0.90-1.00 ms | 11.09-11.20 ms |
| the hay cart's orbit, without | 171.1 | 2.08-2.32 ms | 13.68-14.65 ms |
| with | 182.8 | 2.23-2.55 ms | 14.03-15.01 ms |

The square turned away for a second and back: the first frame with it against without differs only where the gas and
the fountain's spray do (0.38 levels on average, as between two runs); no shadow in that view came earlier.

## Decision

REJECT and taken out: 12 more pages a frame in the orbit (its shadow passes 0.15-0.23 ms) for nothing seen in the
showcase. A caster's shadow out of its own view is left to the pixels' requests, a few frames late.

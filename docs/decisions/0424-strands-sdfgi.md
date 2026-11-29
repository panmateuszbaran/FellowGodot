# 0424 — The strands' ambient light from SDFGI's probes

Status: **KEEP** (wherever strands are drawn and the environment has SDFGI) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/effects/fellow_strands.glsl` (`ambient_light_at()`, `sdfgi_diffuse()`: the
scene's forward GI's `sdfgi_process()` without its specular; the SDFGI block and textures, bindings 16-18),
`effects/fellow_strands.{h,cpp}`, `forward_clustered/render_forward_clustered.cpp` (`_fellow_render_strands`: SDFGI's
block and probe textures) · Check: `bench/hair_check.gd --room=1 [--render_mode=strands]` on lavapipe

## Problem

Decisions 0418-0423's strands (hair and grass) took their ambient light from the environment — its ambient colour or
the sky's radiance — wherever they were. Under a roof, in a room or an arcade, a surface's ambient light is SDFGI's
(the showcase has it on): the ribbons and every opaque surface got the room's bounced light, the strands the sky's.
Gap analysis m283: hair indoors would be lit as outdoors.

## Change

The strands' ambient light at each segment end is SDFGI's where its cascades reach — the probes about the point
(trilinear, weighted towards the normal, their occlusion), the first cascade holding it, blended into the next at its
edge and into the environment's at the last's — as the scene shader's forward GI lights a transparent surface. Without
SDFGI (or with the unshaded debug draw) the environment's, as before.

## Checks (lavapipe, 960 × 540, `hair_check.gd --room=1`)

The head in a room of 4 × 3 × 4 m with warm walls, open towards the sun but for a lintel, SDFGI on (4 cascades, a
0.1 m cell); the environment's ambient colour a cool grey-blue. The hair's mean levels (R, G, B), ribbons → strands:

| view | ribbons | strands |
|---|---|---|
| back | 79.6 61.2 50.3 | 79.8 63.7 54.7 |
| side (in the room's shade) | 36.8 23.6 16.8 | 35.7 23.3 17.3 |
| front | 67.6 41.2 30.2 | 66.5 40.5 29.6 |

The shaded side's warm balance (red over blue 2:1) is the room's bounce: the environment's ambient would have made the
strands there bluer than the ribbons. Figure: `docs/showcase/hair_strands_sdfgi_m284.jpg` (the ribbons above).

The regression suite: 49 of 49 exact.

## Decision

KEEP: indoors the strands take the room's light as the ribbons and the walls do.

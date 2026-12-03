# 0449 — SDFGI in rooms: contact occlusion and an ambient cube tried; the environment's occlusion measured

Status: **REJECT** (both tried changes removed: `sdfgi/contact_occlusion`, `sdfgi/probe_ambient_cube`); the
environment's own occlusion (`sdfgi_use_occlusion`) left to the environment · Branch `fellow/geometry` · Code (removed):
`servers/rendering/renderer_rd/shaders/environment/gi.glsl`, `sdfgi_integrate.glsl`,
`servers/rendering/renderer_rd/environment/gi.cpp`, `servers/rendering/fellow_settings.*` · Check: GI Lab's room
(`gi_room`, `gi_room_dark`) and GI Arcade's four views against the path tracer on lavapipe (320 × 180,
`benchmarks/tools/gi_reference_compare.py`, log-ratio maps); the environment's occlusion also on the RTX 5070 Ti laptop
(job m300a: 1280 × 720 against job m296a's references, and its GPU time at 1080p)

## Problem

With decision 0447 GI Lab's room is +0.27 / 0.41 stops off the path tracer's sixteen bounces (bias / error a pixel), its
first bounce +0.54 / 0.65 off one. Where: the floor by the window wall, between the sun's patches, gets 10-30 times the
path tracer's first bounce (luminance 0.010-0.024 against 0.001-0.003); the walls and the ceiling a little too bright
along their edges. Three causes were possible: what lies within a probe spacing of a point (a corner, a table) that
eight probes 1.6 m apart cannot see; the probes' second-order spherical harmonics, which ring — a floor under a probe
that sees a bright patch below it gets light from above (computed for a cone of 30 degrees below: 3.7 % of the
irradiance facing it, where the truth is none); or probes the point cannot see at all (outside the room, beyond the
wall), which the gather weighs by distance and the normal only.

## Tried

**Contact occlusion** (`sdfgi/contact_occlusion`, 4, 8 or 16 cells, and `_cone`): the probes' diffuse light at a point
multiplied by its visibility through five cones of SDFGI's distance field (the normal and four at 50 degrees from it;
each cone's visibility the least, over steps of 1, 2, 4, 8 cells, of the field's distance over the cone's radius there;
the finest cascade that holds them).

**An ambient cube** (`sdfgi/probe_ambient_cube`): beside the spherical harmonics, each probe's rays also summed into
the irradiance facing +x, −x, +y, −y, +z, −z (cosine-weighted; six more rows of the probes' history), and the probes'
irradiance texture written from the cube (Valve's: the faces the normal leans to, by its squared components) — no
light from behind a face. The reflections kept the harmonics. A first version took the cosines in SDFGI's space, whose
y is stretched by `y_mult` (1.5): its floors and ceilings got 20 % too much, its walls 11 % too little; the second took
them in the world's directions.

Bias / error in stops:

| | GI Lab's room, 16 bounces | its first bounce | GI Arcade, 16 bounces |
|---|---:|---:|---:|
| as is (decision 0447) | +0.27 / 0.41 | +0.54 / 0.65 | −0.26 / 0.33 |
| contact occlusion, 8 cells, cones 0.6 | −0.27 / 0.48 | +0.06 / 0.50 | −0.51 / 0.52 |
| ambient cube, SDFGI's space | +0.23 / 0.38 | +0.46 / 0.56 | −0.33 / 0.39 |
| ambient cube, the world's directions | +0.24 / 0.39 | +0.51 / 0.60 | −0.29 / 0.36 |
| the environment's occlusion | +0.08 / 0.35 | +0.44 / 0.57 | −0.28 / 0.34 |
| a march towards each probe (milestone 301, 12 steps) | +0.19 / 0.34 | +0.45 / 0.57 | −0.30 / 0.36 |

On the RTX (job m300a, 1280 × 720; the same build as decision 0447's check): GI Lab's room 0.41 → 0.35 with the
environment's occlusion, its sealed box (black in the reference) 0.0224 → 0.0026; GI Arcade 0.39 → 0.41 (the gallery
0.75 → 0.79, the shutter room 0.67 → 0.69). Its GPU time at 1080p: GI Lab 1.680 → 1.783 ms a frame (the GI pass 0.330
→ 0.419), GI Arcade 1.947 → 2.018 ms (0.416 → 0.501).

* **Contact occlusion** darkens everything near anything. The first bounce lands right on average (+0.06) but the
  error stays 0.50, and with all bounces the room turns a quarter of a stop too dark and GI Arcade, already too dark,
  half a stop: the probes' light already holds most of what the cones take away. The floor by the window wall
  darkened only with the rest.
* **The ambient cube** changed the floor by the window wall by under 5 %: the harmonics' ringing is not its light. In GI
  Lab it helped a little (0.41 → 0.39), in GI Arcade it hurt (0.33 → 0.36: the shutter room's ringing light had been
  making up for light it lacks).
* **The environment's occlusion** (Godot's: each probe's visibility of the cells around it, flood-filled) takes the
  bands along the walls away and part of the floor's light: the probes it hides are outside the room. In GI Lab the
  closest SDFGI gets (0.35, the sealed box's leak an eighth); in GI Arcade a little worse; 0.07-0.10 ms at 1080p.

## Decision

REJECT both, removed. Part of the room's remaining error is the probes' visibility — the environment's occlusion
handles that where rooms are closed, at its cost, and stays the environment's choice (Godot's default, off):
FellowEngine does not turn it on, since GI Arcade loses by it.

**Also tried (milestone 301): a visibility of FellowEngine's own** (`sdfgi/probe_visibility`, removed): the distance
field marched from the point (lifted by the normal bias) towards each of its eight probes, sphere-traced up to 12 steps,
to a cell short of the probe; a step within 0.2 cells of a solid hides the probe (its weight × 0.01, as the
environment's occlusion). GI Lab's room 0.41 → 0.34 (bias +0.27 → +0.19: the bands along the walls' edges gone, as with
the environment's occlusion), its first bounce 0.65 → 0.57; GI Arcade 0.33 → 0.36 (its gallery 0.64 → 0.74: the march
sees its curtains as solid, as SDFGI's cells have them; decision 0437's covers are not in the gather). No better than
the environment's occlusion, and more reads. The floor by the window wall, the largest error left, is not visibility
either: per point the march, the occlusion and the cones disagree (the march halves some points and brightens others);
its probes, 1.6 m up, see the window from inside the room, the floor at the wall's foot does not — parallax that only a
trace from the point itself (the screen gather, decision 0308: GI Lab's room 0.17) removes.

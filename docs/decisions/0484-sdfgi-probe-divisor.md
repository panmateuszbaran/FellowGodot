# 0484 — SDFGI's probes four cells apart instead of eight: barely nearer the path tracer, three times the frame (reverted)

Status: **REJECTED** (reverted in milestone 333 before it was committed: the engine's code as milestone 332's) · Branch
`fellow/geometry` · Code (as tried; a local work-in-progress commit, not pushed): `environment/gi.{h,cpp}` (the
cascades' probe spacing from `SDFGI::PROBE_DIVISOR` to a member read at startup, every use of it, the occlusion
pre-pass skipped for another spacing), `servers/rendering/fellow_settings.{h,cpp}` (`sdfgi/probe_divisor` 16 or 32,
startup) · Check: GI Rooms against the path tracer on lavapipe; job m333a on the RTX (the osteria inside)

## Problem

After decisions 0480 and 0483 SDFGI's bounce light in a small room is still too bright: GI Rooms' room lit only through
a doorway +1.52 stops above the path tracer with the three fixes together, the sealed closet lit at all. SDFGI's
probes are a cascade's side over 16, eight cells apart — 1.6 m at the default 0.2 m cell — so that a room 3 m wide holds
one or two of them, and its walls take their light from probes beyond them (the visibility of 0480 drops those it
cannot see, leaving a few).

## Change (as tried)

`sdfgi/probe_divisor` (startup): 16 (stock's) or 32 — the probes four cells apart (0.8 m), eight times as many in each
cascade (33³ in place of 17³). Everything SDFGI derives from the spacing (the probes' grid and textures, the cascades'
scroll steps, the light's lookups in the integrate and direct-light passes) follows the member; Godot's occlusion
pre-pass, written for 8 cells a probe, is not run with 32.

## Measurements

Lavapipe, 320 × 180, GI Rooms against sixteen path-traced bounces, the screen gather with the visibility (0480),
`hit_face` 1 (0483) and the bounce feedback 1.0 — bias / error in stops:

| | probes 8 cells apart | 4 cells apart |
|---|---|---|
| the room lit through a doorway | +1.52 / 1.59 | +1.54 / 1.63 |
| the corridor | −0.37 / 0.47 | +0.09 / 0.44 |
| the lit room | +0.29 / 0.35 | +0.07 / 0.23 |
| mean (three views) | +0.48 / 0.80 | +0.57 / 0.77 |
| the closet (black in the path tracer; luminance) | 0.0099 | 0.0142 |

(GI Lab's run was stopped once these were in.) The doorway room — the error the change was for — is unchanged: its
light comes through the doorway from the probes outside whatever their spacing, and its walls' faces are lit by
the cells' own bounce, not by more probes. The lit room and the corridor come a little nearer; the closet is lit more.

RTX (job m333a, the showcase's osteria inside at 1080p, passes' timestamps, three runs each):

| | 16 | 32 |
|---|---|---|
| the frame's GPU time | 9.50, 9.65 (8.59, 8.60 after) | 28.2, 27.8 |
| Render SDFGI | 0.22 | 12.58 |
| SDFGI Jump Flood Optimized, Store, Update SDF, Average Probes | not in the top passes | 1.53, 0.91, 0.63, 0.48 |

With 32 SDFGI voxelized cascades again in most frames of a still camera (the jump flood and the store are a
voxelization's passes); why was not looked into, since even the probes' own work alone (seven times as many probes'
rays) would cost more than the rest of SDFGI together.

## Decision

REJECTED, reverted: a few hundredths of a stop on average, nothing where the error is, for a frame three times longer.
SDFGI's remaining small-room error is the cell's bounce light (its faces lit from inside the wall's other side and from
the probes through doorways), not the probes' spacing. The work-in-progress commit stays out of `fellow/geometry`.

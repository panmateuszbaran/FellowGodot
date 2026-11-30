# 0434 — The screen gather's first bounce in outdoor shade: the field's surface bias; a screen trace before the field

Status: **KEEP** (`rendering/fellow/sdfgi/screen_gather_screen_trace`, 1.5 m: on wherever the SDF gather is) · Branch
`fellow/geometry` · Code: `servers/rendering/renderer_rd/shaders/effects/fellow_sdf_gather.glsl` (`screen_trace()`,
`voxel_light_at()`), `effects/fellow_sdf_gather.{h,cpp}`, `forward_clustered/render_forward_clustered.cpp`,
`servers/rendering/fellow_settings.*` · Check: decision 0308's method on the RTX 5070 Ti laptop (session
`m291a_capture`, jobs m292a-e: the path tracer at 16 bounces and at one), the leak into GI Lab's sealed box; Sponza's
GPU time; the showcase; lavapipe

## Problem

Decision 0433 found the screen gather's light in outdoor shade half a stop to a stop too dark against the path tracer:
Bistro's street (−0.47 to −0.91 stops on three of its four cameras), GI Arcade's gallery and shutters (−0.68, −0.72);
GI Lab's open views and its sunlit room right. Where does it go?

## Diagnosis

**The first bounce or the further ones.** The gather without SDFGI's bounce (`env.sdfgi_bounce_feedback` 0) against the
path tracer's first bounce alone (`raytracing_gi_reference` 1): GI Lab's room right (+0.04 / 0.19), the arcade's gallery
and shutters −0.74 and −0.73, Bistro's street −0.33, −0.66, −0.16, −0.66 — most of the deficit is in the first bounce.
(SDFGI's bounce feedback at 1 instead of the bench's 0.5 brightens the street and the arcade towards the truth, 0.35 →
0.34 stops off a pixel over all, but GI Lab's room +0.74 and its sealed box lit: not the cause.) Mapped per pixel, the
first bounce is dark over every shaded surface of the gallery, the shutter's room and the street alike.

**The field's surface bias.** The gather's rays, as SDFGI's own, stop where the field is within a cell of a surface
(`sdfgi/trace_surface_bias` 1): a gap narrower than two cells is closed, and a ray grazing a floor ends on it long before
the sunlit part it was heading for. At 0.5 and 0.25 cells:

| | the gather (bias 1) | bias 0.5 | bias 0.25 |
|---|---:|---:|---:|
| all cameras, against the 16-bounce reference | −0.16 / 0.35 | +0.00 / 0.33 | +0.19 / 0.38 |
| the arcade's gallery / shutters | −0.68 / −0.72 | −0.39 / −0.18 | +0.05 / +0.31 |
| Bistro's street, its darkest camera | −0.91 | −0.39 | +0.29 |
| GI Lab's room (lit through its window) | −0.01 / 0.19 | +0.71 / 0.86 | +1.12 / 1.23 |
| GI Lab's sealed box (any light a leak; mean linear luminance) | 0.0076 | 0.0228 | 0.0318 |

The bias that opens the gaps lets rays through GI Lab's 10 cm walls (half a cell): its room 0.7 stops too bright, its
sealed box three times as lit. No single bias is right for both. (The sealed box's light with the bias at 1 is SDFGI's
bounce: without it, 0.0004.)

## Change

`sdfgi/screen_gather_screen_trace` (metres, 0: off): each probe ray's first metres marched through the depth buffer
before the field — sixteen steps spaced quadratically, from 2 cm off the probe's surface. On screen the surfaces are
where they are: a ray that passes in front of every depth sample goes on into the field from the last point seen free;
one that goes behind a sample by less than 0.25 m (and 5 % of its distance) has hit that surface, its light SDFGI's voxel
light half a cell off it (`voxel_light_at()`, as a hit in the field takes it); behind a sample by more (what is behind it
unknown) or off screen, the field takes over. A sample on the probe's own plane is grazed, not hit. At 0 the gather is
as it was.

## Measurements

Against the 16-bounce reference (bias / error, stops; the field's bias at 1):

| | the gather | screen trace 1.5 m | 4 m | (bias 0.5, for scale) |
|---|---:|---:|---:|---:|
| all 22 cameras | −0.16 / 0.35 | −0.15 / **0.34** | −0.15 / 0.33 | +0.00 / 0.33 |
| GI Lab's room / its dark side | 0.19 / 0.18 | **0.17 / 0.15** | 0.17 / 0.16 | 0.86 / 0.68 |
| GI Arcade: along, tree | 0.09, 0.13 | 0.08, **0.06** | 0.08, 0.06 | 0.05, 0.08 |
| GI Arcade: gallery, shutters | 0.72, 0.75 | 0.69, 0.77 | 0.71, 0.77 | 0.49, 0.28 |
| Bistro's street (four cameras) | 0.54 0.78 0.22 0.97 | 0.54 **0.66 0.17** 0.99 | 0.53 0.65 0.17 0.98 | 0.46 0.64 0.15 0.61 |
| GI Lab's sealed box (mean linear luminance) | 0.0076 | 0.0092 | 0.0128 | 0.0228 |

The first bounce alone (SDFGI's bounce off) against the one-bounce reference: 0.35 → 0.32 stops off a pixel, its sealed
box 0.00039 → 0.00045 (the extra light in the box with the bounce on comes through SDFGI's own bounce). Better on 16 of
the 22 cameras, worse on three (Bistro's darkest street camera +0.02, the shutters +0.02, a Sponza camera +0.01).
Sponza's flythrough at 1080p: the frame's GPU time 6.74-6.93 ms with the gather, 6.79-6.89 with the screen trace — none
measurable (16 rays a probe, a probe a 256 pixels, 16 depth samples a ray).

What it does not do: the arcade's gallery and shutters and Bistro's darkest street camera stay 0.7-1 stop dark. A bias
of 0.5 brightens them (and leaks). SDFGI's debug view of GI Arcade beside its direct light (job m293a; figure
`docs/showcase/gi_arcade_sdfgi_voxels_m292.jpg`) shows why: the sunlit floor's voxel light is as bright as its direct
light (GI Arcade is untextured, so no albedo mismatch with the reference either), but the folded double-sided curtains
hung between the columns are voxelized as solid blocks that fill the colonnade's openings, their folds and the gaps at
their gathered hems closed — the gallery behind them sees a wall where the path tracer sees cloth with light around it,
and those openings are off screen from inside the gallery. Thin cloth in SDFGI's cells, not the gather. Left out of
SDFGI's voxels altogether (`gi_arcade.gd --arcade_curtains_gi=0`, job m293b; the reference keeps them) the gallery goes
from −0.67 to +0.76 stops and the shutters from −0.76 to +0.90: the cloth blocks about half of what it covers — solid
voxels block all of it, none nothing.

## Decision

KEEP, on (1.5 m) wherever the SDF gather is: a small, consistent gain without the leak a smaller bias brings, at no
measurable cost; 4 m gains 0.01 more and leaks a third more through SDFGI's bounce. The ray-traced gather does not use it (its rays
see thin geometry as it is). The rooftops showcase (its gather on) looks the same with it in five views, its square's
frame 10.29-10.51 against 10.23-10.39 ms.

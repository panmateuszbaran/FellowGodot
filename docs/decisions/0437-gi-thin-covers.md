# 0437 — Thin cloth in SDFGI: covers with a coverage mask

Status: **KEEP** (a node: `FellowGICover3D`; nothing changes without one) · Branch `fellow/geometry` · Code:
`modules/fellow_world/fellow_gi_cover_3d.*`, `servers/rendering/renderer_rd/effects/fellow_gi_cover.*`,
`servers/rendering/renderer_rd/shaders/fellow_gi_cover_inc.glsl`, `shaders/environment/sdfgi_integrate.glsl`,
`shaders/environment/sdfgi_direct_light.glsl`, `environment/gi.cpp`, `shaders/effects/fellow_sdf_gather.glsl`,
`effects/fellow_sdf_gather.cpp`; the editor's gizmo and preset (`modules/fellow_editor`);
`benchmarks/project/scenes/gi_arcade.gd` (`--arcade_cover=1`) · Check: decision 0308's method on lavapipe (GI Arcade at
320 × 180, 240 frames a camera, linear EXRs, the exposure frozen, against the path tracer's 16 bounces — lavapipe has
`VK_KHR_ray_query`), the regression suite; the RTX 5070 Ti laptop's own reference at 1280 × 720 (milestone 296, job
m296a)

## Problem

Decision 0434 found the screen gather's light in GI Arcade's gallery and at its shutters 0.7 stops too dark against the
path tracer, and why: the folded, double-sided curtains hung between the colonnade's columns are voxelized in SDFGI's
0.2 m cells as solid blocks that fill the openings — the gaps between their folds and around their gathered hems
closed, rays stopped a cell short of them by the field's surface bias. Left out of the voxels altogether the gallery was
0.76 stops too bright: the cloth stops about half of it. No surface bias is right for both the cloth and a thin wall
(0434), and a cell's occupancy cannot tell a curtain from a 10 cm wall.

## Change

`FellowGICover3D` (`modules/fellow_world`): a box of `size` around the cloth, its Z the thin axis, whose mid-plane
carries a 64 × 64 coverage mask — the share of each texel the cloth covers seen along Z, from its `MeshInstance3D`
descendants' triangles that reach into the box (rasterized on the CPU at 4 × 4 samples a texel when the node enters the
tree; `mask_from_meshes` off: covered all over), times `strength`. The scene side hands each cover (its transform, size,
strength and mask) to `RendererRD::FellowGICover` on the render thread: a uniform buffer of up to 64 covers (the affine
map from world space to each one's unit box) and a 64-layer R8 texture array of masks, always bound (no cover: a count
of 0).

The cloth stays in SDFGI's cells — their light is the cloth's, the side a ray meets. A ray of the field that ends on a
cell inside a cover's box (widened across the cloth by two of the hit cascade's cells, where the cloth's cells reach)
takes that light for the share the mask covers where the ray crosses the mid-plane, and goes on from beyond the box for
the rest, through up to five covers; a ray that starts inside a cover's box (one leaving the cloth itself) goes through
it without stopping. Three ray kinds do so (`fellow_gi_cover_inc.glsl`): SDFGI's probe rays (`sdfgi_integrate.glsl`,
the march again from beyond the cloth in `fellow_integrate_trace()`), its cells' shadow rays towards the lights
(`sdfgi_direct_light.glsl`: the light through the open share) and the screen gather's rays (`trace_covers()`). The
editor draws the box and its mid-plane, with handles for its size; the FellowEngine menu adds one (Add GI Cover: 2 × 3 m,
half covered all over).

## Measurements

Bias / error in stops against the path tracer (mean log₂ of the luminance ratio and its mean magnitude over 4 × 4
pixel blocks the reference lights; figure `docs/showcase/gi_arcade_covers_m294.jpg`, the gallery and the shutters):

| the screen gather | curtains voxelized | curtains left out of SDFGI | under covers |
|---|---:|---:|---:|
| along the colonnade | −0.12 / 0.12 | −0.00 / 0.06 | −0.06 / 0.06 |
| the gallery | −1.57 / 1.57 | +0.15 / 0.42 | **−0.58 / 0.64** |
| the shutters | −1.80 / 1.80 | +0.28 / 0.56 | **−0.77 / 0.77** |
| the tree | −0.08 / 0.09 | −0.03 / 0.04 | −0.05 / 0.05 |
| all four | −0.89 / 0.89 | +0.10 / 0.27 | −0.36 / 0.38 |

| SDFGI alone | curtains voxelized | left out | under covers |
|---|---:|---:|---:|
| the gallery | −1.91 / 1.91 | −0.08 / 0.49 | −0.82 / 0.91 |
| the shutters | −1.72 / 1.72 | +0.26 / 0.48 | −0.75 / 0.76 |
| all four | −0.95 / 0.96 | +0.04 / 0.27 | −0.42 / 0.45 |

The covers take the gallery and the shutters from 1.6-1.9 stops too dark to 0.6-0.8 (the error over the four cameras
0.89 → 0.38 with the gather, 0.96 → 0.45 with SDFGI alone); the cameras that see no curtain between them and the light
(along the colonnade, the tree) as before within 0.06.

A first design took the cloth out of SDFGI's cells (the cover's descendants' instances' flag) and attenuated every ray
crossing the plane by the mask, the cloth adding no light of its own: the gallery −0.94, the shutters −1.26 (all four
−0.59 / 0.60) — the cloth a black hole where it covers. Keeping the cloth's cells for its light and letting the rays
through for the open share is what the table shows.

What is not settled: on lavapipe at 320 × 180 the curtains left out of SDFGI come closest to its reference (+0.10 /
0.27), where on the RTX at 1280 × 720 (decision 0434) they were 0.76 stops too bright and the truth lay half-way.
Milestone 295 (decision 0438) found why: the two path tracers agree image for image (lavapipe fetches the hit
triangles' positions and honours the instances' facing flag as the RTX does; 640 × 360 and 600 frames change nothing),
but lavapipe's SDFGI bounces in the gallery are about a stop darker than the RTX's, every arm alike. In stops the covers
land 58 % of the way from the curtains voxelized to the curtains left out, where the RTX's reference put the truth at
47 %. The RTX's 16-bounce reference at 1280 × 720 with the three arms is the check still to make.

**On the RTX** (milestone 296, job m296a: the current build, 1280 × 720, 600 frames a camera, the same method):

| the screen gather | curtains voxelized | curtains left out of SDFGI | under covers |
|---|---:|---:|---:|
| along the colonnade | −0.05 / 0.08 | +0.10 / 0.11 | +0.01 / 0.04 |
| the gallery | −0.67 / 0.69 | +0.76 / 0.78 | **−0.15 / 0.28** |
| the shutters | −0.76 / 0.77 | +0.90 / 0.96 | **−0.25 / 0.30** |
| the tree | −0.02 / 0.06 | +0.06 / 0.07 | +0.01 / 0.04 |
| all four | −0.37 / 0.40 | +0.46 / 0.48 | **−0.09 / 0.16** |

SDFGI alone: curtains voxelized the gallery −0.45 / 0.55, the shutters −0.43 / 0.50 (all four −0.22 / 0.31); under
covers +0.16 / 0.47 and +0.09 / 0.33 (all four +0.09 / 0.25). On the RTX the covers are the closest of the three arms
wherever a curtain is in the way: the error in the gallery 0.69 → 0.28 and the shutters 0.77 → 0.30 with the gather
(0.55 → 0.47, 0.50 → 0.33 with SDFGI alone), where leaving the cloth out of SDFGI overshoots by 0.8-0.9 stops. In stops
they land 31-36 % of the way from the curtains voxelized to left out, the truth at 46-47 %: still a little dark (the
cloth's own cells hold some light back), half as far off as either alternative. Lavapipe's numbers above were its
dark sunlit walls (decision 0440: its 8-bit filtering of SDFGI's distance field); with `rendering/fellow/sdfgi/precise`
lavapipe gives the RTX's within 0.16 (the gallery and the shutters: voxelized −0.51 / −0.71, left out +0.81 / +0.94,
under covers −0.04 / −0.21; the error over the four cameras 0.34 / 0.49 / 0.15).

Cost: with no cover a branch on the count in each pass (the regression suite: the frames exact). With covers, per ray
that ends on cloth a loop over the covers and up to five more marches; on lavapipe not measurable. On the RTX
(milestone 297, job m297a: GI Arcade at 1920 × 1080, its four covers, the screen gather, six interleaved runs each after
a minute's heat soak): the GPU's frame 2.33 → 2.45 ms (+0.12 ms, +5 %; the covers' runs at a 3 % higher clock).

## Decision

KEEP: an opt-in node for thin cloth, and the frame unchanged without one; on the RTX's own reference (milestone 296) the
best of the three ways to have thin cloth in SDFGI, for 0.12 ms at 1080p. Next: the rooftops showcase's awnings and
banners under covers once it is looked at there.

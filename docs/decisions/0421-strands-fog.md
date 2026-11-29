# 0421 — The strands fogged as the scene shader fogs a surface

Status: **KEEP** (wherever `FellowHair3D.render_mode` is STRANDS) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/effects/fellow_strands.glsl` (`strand_fog()`, `fogged()`),
`effects/fellow_strands.{h,cpp}` (the fog's fields in the frame's uniform buffer, the volumetric fog's texture),
`forward_clustered/render_forward_clustered.cpp` (`_fellow_render_strands`) · Check: `bench/hair_check.gd
--render_mode=strands --fog=0.4`, `--volumetric_fog=0.3` on lavapipe, against the ribbons

## Problem

The scene shader fogs each surface's colour (`fog_process()`, `volumetric_fog_process()`: colour × transmittance + the
fog's light). Decision 0418's strands are composited after the opaque pass with their own light: in fog the hair stood
out unfogged against a fogged background (in the check's fog of density 0.4 the ribbons' hair has a mean level of 173
in the back view; the strands' own light is the same with fog as without it, about 97).

## Change

Each strand's light at each segment end is fogged as the scene shader fogs a fragment there: the environment's fog
(exponential or depth; its height fog, sun scatter and aerial perspective, from the same environment fields
`RenderSceneDataRD::update_ubo()` reads) and the volumetric fog (its 3D texture at the point's screen position and
depth, the same length and detail spread), combined as the scene shader combines them (not the legacy blending).

## Checks (lavapipe, 960 × 540, `hair_check.gd`, TAA)

The hair's mean levels (R, G, B) in the views' crops, ribbons → strands:

| view | fog 0.4 | volumetric fog 0.3 |
|---|---|---|
| back | 173.0 164.7 156.0 → 171.5 163.9 155.6 | 174.1 170.4 168.7 → 172.6 169.7 168.4 |
| side | 178.5 169.7 161.1 → 176.2 167.9 159.5 | 171.6 166.3 163.7 → 169.2 164.6 162.3 |
| front | 204.3 197.2 189.2 → 203.8 196.8 188.8 | 195.5 192.7 191.4 → 195.2 192.4 191.1 |

Figure: `docs/showcase/hair_strands_fog_m281.jpg`.

## Decision

KEEP: in fog the strands match the ribbons within 0.3-2.4 levels on average.

# 0614 — FellowHair3D's rasterized strands lit as fibres

Status: **KEEP** (a property, Kajiya-Kay by default; the showcase's strands use it) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/fellow_hair_fibre_inc.glsl` (new), `scene_forward_lights_inc.glsl`,
`effects/fellow_strands.glsl`, `modules/fellow_fluid/fellow_hair_3d.{h,cpp}`, `showcase/scripts/fellow_person.gd` ·
Check: three people's strands against their cards on lavapipe, front-lit and backlit; new suite scene
`hair_strands_fibres`.

## Problem

Decision 0607 lights the showcase's hair cards as fibres. The strand rasterizer still lit strands as the ribbons'
material does (decision 0248): Kajiya-Kay's diffuse wrapped about a normal facing the eye, two specular lobes on
shifted cones, and an ad hoc light through the hair from behind, with the factors decision 0427 gave them. With
decision 0613's colours, the strands and the cards were the same colour but not lit alike. Backlit, Giulia's cards take
a light sheen over the top (the fibres' TT and R), and her strands stay brown.

## Change

* **The fibres' functions in their own include** (`fellow_hair_fibre_inc.glsl`, moved unchanged from
  `scene_forward_lights_inc.glsl`), shared by the scene shaders (under `LIGHT_HAIR_USED`, as before) and the strand
  rasterizer.
* **`FellowHair3D.shading`**: `SHADING_KAJIYA_KAY` (the default, as before) or `SHADING_FIBRES`. With fibres, the
  rasterizer lights a strand point as `BaseMaterial3D.hair` lights a card. It takes the fibres' three lobes and the rest
  (`fellow_hair_scatter`) for a fibre along the strand, of the strand's colour, at `fibre_roughness` (0.2) and the
  cards' 2° tilt. Its diffuse is Lambert's about the hair's shell normal, out of the scalp's centre, which also takes
  the ambient light, as the cards' outward normals do (decision 0611). The strands' own root and layer occlusion stay.
  It is a flag in the rasterizer's parameters (`info2.y & 4`), the scalp's centre in a field the hair does not use.
* **The ribbons** (shadows only under the strand rasterizer; the hair itself in `RENDER_MODE_RIBBONS` and on
  Compatibility) stay Kajiya-Kay.
* **The showcase**: its rasterized strands use fibres at the cards' roughness (`FellowPerson.strand_fibres`, on).

## Measurements

Lavapipe, 640 × 640, TAA, the people's strands with decision 0613's colours. The hair's mean linear luminance, with its
90th percentile:

| | the cards | Kajiya-Kay | fibres |
|---|---:|---:|---:|
| Giulia, backlit (the sun behind, 15° up) | 0.244 (0.877) | 0.128 (0.171) | **0.220 (0.652)** |
| Marco, front-lit | 0.227 (0.724) | 0.169 (0.753) | **0.187** (0.753) |
| Giulia, front-lit | 0.435 | 0.414 | 0.419 |
| Rosa, front-lit (white) | 0.655 (0.948) | 0.500 (0.723) | 0.442 (0.703) |

Backlit, Giulia's strands go from 52 % to 90 % of the cards' light, and take their light sheen over the top. Marco's
come nearer. Rosa's white bob is darker with fibres than with Kajiya-Kay. Kajiya-Kay's diffuse wraps the light round to
the side away from the sun (a quarter of it there); Lambert's about the shell normal does not. On white hair the diffuse
light is most of it, so her side away from the sun is darker, as it is on her cards. Her strands' root occlusion takes
another 9 % (0.442 → 0.484 at `root_occlusion` 0), and the cards under the strands, darkened (`CARD_UNDER`), show
between them.

**The suite.** `hair.gd`'s `fibres` and a new scene `hair_strands_fibres` (the strand scene, lit as fibres) in the
groups `base` and `mobile`. The cards' scenes that use the fibres' functions (`hair_fibres`, `hair_back_faces`) are
identical with the functions in their include. The suite with the release template: 338 of 340 scenes identical to
their goldens; `gi_cover` 1 level off in 0.08 % of its pixels, and under `sdfgi_gather` in 0.0007 % with its
release picture too: SDFGI's known variation (milestone 445), in a scene without hair.

## Decision

KEEP, Kajiya-Kay by default (existing scenes unchanged); the showcase's strands, still off, use fibres.

Not done: the ribbons with fibres (`BaseMaterial3D.hair` needs the fibre along the binormal and no `light()` function,
which the ribbons' self-shadow code edits); the strands' occlusion matched to the cards'. Strands on by default in the
showcase need their cost on a GPU for the crowd first (decision 0386: 24 000 strands a person, thinning beyond
3 m).

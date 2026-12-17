# 0611 — hair's back faces keep their front's normal

Status: **KEEP** (materials that write `HAIR`: the showcase's hair cards) · Branch `fellow/geometry` · Code: the scene
shaders of the three renderers (`scene_forward_clustered.glsl`, `scene_forward_mobile.glsl`, gles3 `scene.glsl`) ·
Check: Rosa's outline with each part of her hair's lighting switched off in turn, the people rendered before and after
on lavapipe, new suite scene `hair_back_faces` on the three renderers.

## Problem

Close up, a dark line ran round the showcase's hair where it met the sky: on Rosa's white bob a line one or two pixels
wide, almost black. Decision 0610's fill did not change it. Switching off one part of the hair's lighting at a time
(Rosa at 0.83 m, 640 × 640):

| switched off | the line |
|---|---|
| decision 0607's fibres (GGX's lobe instead) | stays |
| SSAO | stays |
| the sun's shadows | stays |
| the sky's reflections | stays |
| the sky's ambient light | stays |
| the anisotropy | stays |
| alpha blending (cut at 0.5) | dots along the edge |
| the lighting (unshaded) | **gone** |
| back faces (culled) | **gone** |

The hair cards are drawn from both sides (`CULL_DISABLED`). Godot turns a back face's normal towards the eye. Where a
card curves over at the silhouette its back face shows, and that normal points into the head, away from the sun and
the sky, so the pixel is lit as the inside of the hair is.

## Change

A material that writes `HAIR` keeps its normal on its back faces: `DO_SIDE_CHECK`'s flip is skipped under
`LIGHT_HAIR_USED`, in the three renderers' scene shaders. A hair card stands for a layer of the hair, whose outside its
normals give, and its back face is lit as that outside is. The fibres' own light (decision 0607) never used the normal,
so only the diffuse light, the environment's and the shadow lookup change. Every other material compiles as before.

The normals have to point out of the hair. Over each person's hair mesh, the share of vertices whose normal points
towards the head's middle: Aldo 0 %, Luca 0 %, Marco 0.7 %, Kenji 1.5 %, Rosa 7.8 % (the bob's inner layer round the
face). Giulia's ponytail reads 35.5 %, but it hangs behind the head, and its cards wrap round the tail's own axis.
Amara's afro reads 31.1 %, but it is drawn without the fibres (curly hair has no flow map), so it is not changed.

## Measurements

**Rosa's outline** at 0.83 m: the pixels within two of the sky above the horizon (about 7 600), and those of them
darker than 110 (the sky is 173, her hair about 200):

| | darker than 110 | darker than 140 |
|---|---:|---:|
| normals flipped (before) | 98 | 381 |
| **normals kept** | **22** | **235** |
| back faces culled (for reference) | 22 | 295 |

**The people** (lavapipe, 640 × 640, the same scenes as decision 0610's, both with the fill), pixels changed by more
than 4 levels:

| | pixels | luminance | 20+ levels darker | 20+ levels brighter |
|---|---:|---:|---:|---:|
| Rosa at 0.83 m | 2 486 | 95.3 → 128.9 | 151 | 1 373 |
| Aldo at 0.83 m | 359 | 51.4 → 78.2 | 0 | 217 |
| Giulia at 3.3 m | 134 | 79.1 → 105.4 | 0 | 64 |
| Amara at 3.3 m | 0 | | | |

Rosa's outline goes, and so does a bright line down the inner edge of her bob by the cheek. The darker pixels are the
ends of the bob under her jaw on the right, now lit as their underside. Aldo's stray cards at his temple turn from black
lines to dark grey, and Giulia's ponytail loses most of its black stripes.

**The suite.** New scene `hair_back_faces` in the groups `base`, `mobile` and `compatibility`: two caps of white hair
cards, open below and drawn from both sides, seen from a little below. Left without the fibres (the back faces' normals
flipped), right with them (kept).
The suite with the release template: 331 of 332 scenes identical to their goldens (`hair_fibres` among them),
release and debug identical everywhere. `gi_cover` was 1 level off in 0.08 % of its pixels, SDFGI's known variation.

The change is in the preprocessor: no cost.

## Decision

KEEP, for every material that writes `HAIR` (a FellowEngine built-in: no stock material changes).

Rejected:

* Culling the cards' back faces. That also removes the outline, but the inside of the hair and the cards seen from
  behind go with it (Rosa's bob from below, the ponytail's far side).
* A normal across the fibre towards the eye, as some engines' hair shading uses. It makes the cards' orientation
  irrelevant, but it also drops the hair's shading as a volume (the side away from the light stays lit), which would
  change all of the hair, not only its back faces.
* A separate render mode for it. Every hair card wants it, and a material that writes `HAIR` is a hair card.

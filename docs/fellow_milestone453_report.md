# FellowEngine — milestone 453 report (hair's back faces keep their front's normal)

Status: **FINAL** (2026-12-17). Branch `fellow/geometry`. Decision 0611. The cloud container; no GPU.

## What

Close up, a dark line ran round the showcase's hair against the sky. Milestone 452 found it was not the texture: it
went when the hair was drawn unshaded or with its back faces culled. It stayed without the fibres, SSAO, the shadows,
the sky's light or the anisotropy. The hair cards are drawn from both sides, and Godot turns a back face's normal
towards the eye. At the silhouette, where a card curves over, that normal points into the head, away from the light.

**The change (decision 0611):** a material that writes `HAIR` keeps its normal on its back faces, in the three
renderers' scene shaders. A hair card stands for a layer of the hair, whose outside its normals give. The fibres' own
light never used the normal; the diffuse light, the environment's and the shadow lookup now see the outside. The
people's hair normals point out of the head (0-7.8 % of vertices inward, Rosa's inner layer by her face the most).

## Measurements

**Rosa's outline** at 0.83 m, the pixels next to the sky darker than 110 (the sky 173, her hair about 200): 98 with
the flipped normals, **22** kept, 22 with back faces culled.

**The people** (lavapipe, 640 × 640), pixels changed by more than 4 levels:

| | pixels | luminance |
|---|---:|---:|
| Rosa at 0.83 m | 2 486 | 95.3 → 128.9 |
| Aldo at 0.83 m | 359 | 51.4 → 78.2 |
| Giulia at 3.3 m | 134 | 79.1 → 105.4 |
| Amara at 3.3 m | 0 (her afro is not lit as fibres) | |

Rosa's bob loses its outline and a bright line by her cheek. Only the bob's ends under her jaw darken (151 pixels),
lit now as their underside. Giulia's ponytail loses most of its black stripes.

**The suite.** New scene `hair_back_faces` on Forward+, Mobile and Compatibility: two caps of white hair cards, open
below and seen from below, without the fibres (the normals flipped) and with them (kept).
The suite with the release template: 331 of 332 scenes identical to their goldens (`hair_fibres` among them),
release and debug identical everywhere. `gi_cover` was 1 level off in 0.08 % of its pixels, SDFGI's known variation.

No cost: the change is in the preprocessor.

## Next

* Eyes close up: the showcase cuts the cornea away, so the eyes have no catchlight of their own.
* FellowHair3D's strands with the fibre model (they still look worse than the cards).
* On the RTX when the GPU is free again: the exported showcase's first start with the people baked (milestone 451).

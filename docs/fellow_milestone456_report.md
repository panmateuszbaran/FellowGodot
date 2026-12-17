# FellowEngine — milestone 456 report (FellowHair3D's rasterized strands lit as fibres)

Status: **FINAL** (2026-12-17). Branch `fellow/geometry`. Decision 0614. The cloud container; no GPU.

## What

Milestone 455 gave the strands the cards' colours. They were still lit differently: the cards as fibres (decision 0607),
the strands by Kajiya-Kay's ad hoc lobes. Backlit, Giulia's cards take a light sheen over the top, and her strands stay
brown.

**The change (decision 0614):**

* `FellowHair3D.shading`: `SHADING_FIBRES` lights the rasterized strands as `BaseMaterial3D.hair` lights cards: the
  fibres' lobes along the strand, Lambert's diffuse about the hair's shell normal out of the scalp. Kajiya-Kay stays the
  default.
* The fibres' functions moved into their own include, shared by the scene shaders and the strand rasterizer.
* The showcase's strands (still off) use fibres.

## Measurements

The hair's mean linear luminance close up (lavapipe, TAA), strands with milestone 455's colours:

| | the cards | Kajiya-Kay | fibres |
|---|---:|---:|---:|
| Giulia, backlit | 0.244 | 0.128 | **0.220** |
| Marco, front-lit | 0.227 | 0.169 | **0.187** |
| Giulia, front-lit | 0.435 | 0.414 | 0.419 |
| Rosa, front-lit (white) | 0.655 | 0.500 | 0.442 |

Backlit, Giulia's strands reach 90 % of the cards' light instead of 52 %, with the same sheen. Rosa's white bob is
darker: Kajiya-Kay's diffuse wrapped light round to her side away from the sun, which the cards do not have.

The suite with the release template: 338 of 340 scenes identical to their goldens (the new `hair_strands_fibres` and
the cards' `hair_fibres` and `hair_back_faces` among them). `gi_cover` was 1 level off in 0.08 % of its pixels, and
under `sdfgi_gather` in 0.0007 % with its release picture too: SDFGI's known variation (milestone 445's report).

## Next

* The strands' own occlusion and the darkened cards under them, against the cards (Rosa).
* The ribbons lit as fibres too.
* Motion warping with windows (the owner's question today): traversal clips pinned at their hands' contact, and a
  general node for any action.
* On the RTX: the strands' cost for the crowd, before strands can be on by default in the showcase.

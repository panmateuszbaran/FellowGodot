# FellowEngine — milestone 455 report (FellowHair3D's guides each their own colours)

Status: **FINAL** (2026-12-17). Branch `fellow/geometry`. Decision 0613. The cloud container; no GPU.

## What

The M445 assessment named strand hair by default as the way to AAA characters. The showcase's strands
(FellowHair3D, guides traced from the hair cards) are still off: close up they are far darker than the cards. Over
the top of Rosa's hair, in linear luminance, the cards give 0.655, the strand rasterizer 0.307, the ribbons 0.159.

One cause is their colour: FellowHair3D had one root and one tip colour for the whole head, the medians over all the
guides. Rosa's bob is painted near white at the crown and grey at the ends, so her crown was drawn mid-grey.

**The change (decision 0613):**

* `FellowHair3D.guide_colors`: each guide's own root and tip colours. Each strand mixes its three guides' as its
  position between them is. They ride in the guides' texture, for the ribbons and the strand rasterizer alike.
* The showcase takes them from the hair cards' texture near each guide (`FellowPerson.strand_card_colors`). Decision
  0610's fill makes the cards' transparent edges read the strands' colour, not black.

## Measurements

The rasterized strands over the people's hair close up, against the cards:

| | the cards | one colour | the cards' colours |
|---|---:|---:|---:|
| Rosa (white bob, grey ends) | 0.655 | 0.307 | **0.500** |
| Giulia (brown) | 0.435 | 0.422 | 0.414 |
| Marco (brown) | 0.227 | 0.161 | 0.169 |

Rosa's strands go from 47 % to 76 % of the cards' light, her crown white. Hair of one colour changes little.

The suite with the release template: 336 of 338 scenes identical to their goldens (the existing `hair` and
`hair_strands` among them). `gi_cover` was 1 level off in 0.08 % of its pixels, and under `sdfgi_gather` in 0.73 %
with its release picture too: SDFGI's known variation (milestone 445's report), in a scene without hair.

## Next

* The strands' light: Kajiya-Kay's lobes and their occlusion leave them darker than the cards. Decision 0607's fibres,
  which the cards have, would light both alike.
* The ribbons' black patches over Rosa's hair (not their colour).

# 0613 — FellowHair3D's guides each their own colours

Status: **KEEP** (a property, empty by default; the showcase's strands use it) · Branch `fellow/geometry` · Code:
`modules/fellow_fluid/fellow_hair_3d.{h,cpp}`, `servers/rendering/renderer_rd/shaders/effects/fellow_strands.glsl`,
`showcase/scripts/fellow_person.gd` · Check: the showcase's people with strand hair against their cards on lavapipe; new
suite scenes `hair_guide_colors` and `hair_strands_guide_colors` on the three renderers.

## Problem

Decision 0386 grew strands on the showcase's people from guides traced from their hair cards, and they are still off
(`FellowPerson.strand_hair`): "not yet better than the cards". Close up they are far darker. Over the top of Rosa's hair
at 0.83 m (TAA, the sun and the sky), in linear luminance:

| | mean | median |
|---|---:|---:|
| the cards | 0.655 | 0.824 |
| the ribbons | 0.159 | 0.063 |
| the strand rasterizer | 0.307 | 0.317 |

One cause is their colour. FellowHair3D has one `root_color` and one `tip_color` for the whole head. The guides tool
takes them as medians over all the guides. Rosa's painted bob is near white at the crown and grey at the ends, so its
medians, (0.654, 0.625, 0.568) at the roots and (0.438, 0.404, 0.337) at the tips in sRGB, drew her crown mid-grey. With
both colours set to her crown's, (0.9, 0.88, 0.84), the rasterized strands over it measured 0.657, as the cards.

## Change

* **`FellowHair3D.guide_colors`** (`PackedColorArray`, empty). Each guide's root and tip colours, two a guide, sRGB as
  `root_color` and `tip_color`, in the order of `guide_shapes` or of the guides combed. With two for each guide they
  replace the node's two colours. Each strand mixes its three guides' colours by the weights that place it between them,
  from root to tip as before (`smoothstep(0, 0.85, t)`).
* **Where they ride.** In the guides' texture, rows after its two halves (column 0 the root's, 1 the tip's), written
  when the node builds, in sRGB as given. The ribbons' material reads them in its vertex shader (`guide_colored`); the
  strand rasterizer where it lights a point, with a flag in its parameters (`info2.y & 2`). No new binding. Each
  converts them as it does `root_color`: the RenderingDevice renderers take `source_color` uniforms to linear light,
  Compatibility keeps them in sRGB unless its linear colours are on (decision 0574). A first version stored them linear,
  and Compatibility drew the guides' colours darker and redder than the node's own. The ribbons' shader tells which with
  a `source_color` probe (0.5, arriving as 0.21 where converted).
* **The showcase.** `FellowPerson._guide_colors` takes each guide's colours from the hair cards it was traced from: the
  cards' texture at their vertices within 3 cm of the guide's first and last thirds, weighted by the inverse square of
  the distance. The texture's colour under its transparent texels is filled at import (decision 0610), so a vertex on a
  card's transparent edge reads the strands' colour, not black. `FellowPerson.strand_card_colors` (on).

## Measurements

The rasterized strands (`strand_rasterized`) over the people's hair close up, against the cards:

| | the cards | one colour | the cards' colours |
|---|---:|---:|---:|
| Rosa (white bob, grey ends) | 0.655 | 0.307 | **0.500** |
| Giulia (brown) | 0.435 | 0.422 | 0.414 |
| Marco (brown) | 0.227 | 0.161 | 0.169 |

Rosa's strands go from 47 % to 76 % of her cards' light, and her crown is white. Giulia's and Marco's hair is one colour
to begin with, so the cards' colours change little. The ribbons over Rosa's crown: 0.159 → 0.228. Their black patches
are not their colour.

What is left between the strands and the cards is their light, not their colour: Kajiya-Kay's lobes with the factors
decision 0427 gave them, the strands' own root and layer occlusion, and the cards' fibres (decision 0607), which the
strands do not have.

**The suite.** `hair.gd` with `guide_colors`: every third guide blond, the others dark brown, the tips lighter. Two new
scenes in the groups `base`, `mobile` and `compatibility`: `hair_guide_colors` (the ribbons) and
`hair_strands_guide_colors` (the strand rasterizer; Compatibility draws its ribbons with the strands' coverage). The
existing `hair` scene is identical without the property.
The suite with the release template: 336 of 338 scenes identical to their goldens (the existing `hair` and
`hair_strands` among them). `gi_cover` was 1 level off in 0.08 % of its pixels, and under `sdfgi_gather` in 0.73 %
with its release picture too: SDFGI's known variation (milestone 445's report), in a scene without hair.

The colours cost six texture reads and three conversions from sRGB a vertex (the ribbons) or a lit point (the
rasterizer), and only when set.

## Decision

KEEP. The property is empty by default; the showcase's strands, still off, use it.

Rejected:

* Per-guide colours in the guides tool's JSON. They would need every person's guides traced again, and the cards'
  texture after decision 0610's fill is what the strands stand in for.
* A colour texture sampled at each strand's root on the scalp. The strands' colour changes along them (the ends), and
  their roots are not on the cards.

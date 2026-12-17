# 0610 — the colour under transparent texels in glTF files

Status: **KEEP** (an import option, off; the showcase's people use it) · Branch `fellow/geometry` · Code:
`modules/gltf/gltf_document.cpp`, `modules/gltf/gltf_state.{h,cpp}`,
`modules/gltf/editor/editor_scene_importer_gltf.cpp`, `showcase/people/*.glb.import` · Check: the people's textures
measured on the CPU, the people rendered with and without it on lavapipe, new suite scene `alpha_fill`.

## Problem

The showcase's hair cards, eyebrows and eyelashes come from glTF files whose base colour images are black where they are
transparent: Rosa's bob is 62 % transparent texels of mean colour (2, 2, 2), the other hairstyles 40-58 %, the eyelashes
86 %. Filtering and mipmaps average colour without regard to alpha, so that black reaches every texel at a card's edges,
and at the smaller levels most of the card. The hair is blended at its edges (decision 0236's depth pre-pass), so those
dark colours show: Rosa's white bob had a grey rim against the sky, darker a few metres away.

Godot's texture importer can fix this (`process/fix_alpha_border`, off for 3D textures), but it only reaches 4 texels
from an opaque texel, and the scene importer never applies it to images inside a glTF file.

The colour of one mip level is also read by decision 0607's strand weight. `HAIR = strand²`, where strand is a texel's
luminance over the luminance of the texture four levels down. The black pulled those means down, so the weight went up
wherever a card was thin.

## Change

* **The fill.** `GLTFDocument` fills the colour under each texel whose alpha is under 20 of 255, as Godot's
  `fix_alpha_edges` does, but at any distance. A pyramid of alpha-weighted colour sums halves the image down to 1 × 1.
  Going back up, a texel with no weight takes its parent's colour, so each transparent texel gets the alpha-weighted
  colour of the nearest opaque ones (push-pull). The alpha is unchanged. It runs before the image is embedded (Basis
  Universal or uncompressed) or saved as an extracted PNG, and the mipmaps are made from the filled image. An image
  extracted as its file's original bytes is imported with the texture importer's `process/fix_alpha_border` instead.
* **Only where the colour does not show.** The fill applies to an image only if some material uses it as its base colour
  with `alphaMode` MASK or BLEND, and no opaque material does. An opaque material shows the colour under alpha 0, so
  filling it there would change what is drawn.
* **Where it is set.** The scene importer's option `gltf/fix_alpha_border` (off), or `GLTFState.fix_alpha_border` when a
  file is read at run time.
* **The showcase.** The seven people's `.glb.import` files turn it on.

## Measurements

**The textures (on the CPU).** The colour that bilinear filtering and Godot's mipmaps draw where alpha is between 0.1
and 0.9 at each level, as a ratio of the alpha-weighted colour that should be drawn there. Medians, and the share of
those texels drawn more than 20 % too dark:

| | level 0 | level 2 | level 4 (64 × 64) | with the fill, level 4 |
|---|---:|---:|---:|---:|
| Rosa's bob | 1.00 (15 %) | 0.92 (38 %) | 0.53 (79 %) | 0.98 (2 %) |
| Aldo's short hair | 1.00 (18 %) | 0.99 (33 %) | 0.73 (56 %) | 0.97 (2 %) |
| Kenji's short hair | 1.00 (15 %) | 1.00 (27 %) | 0.73 (58 %) | 0.97 (3 %) |
| Giulia's ponytail | 1.00 (10 %) | 1.00 (21 %) | 0.81 (49 %) | 0.98 (4 %) |
| Amara's afro | 1.00 (16 %) | 0.96 (23 %) | 0.89 (33 %) | 0.99 (4 %) |
| the eyelashes (5 people) | 0.74 (62 %) | 0.56 (74 %) | 0.46 (96 %) | 1.00 (0 %) |

Luca's hair (median 0.99, 30 % too dark at level 4) goes to 1 %. Marco's texture has colour under its transparent
texels already (5 % → 0 %). Giulia's and Amara's eyelashes and Giulia's eyebrows are black throughout (mean colour
under 2 of 255), where the ratio means nothing. The fill takes 42 ms on one 1024 × 1024 texture (a C++ copy of the
loops, -O2, beside the suite on two vCPUs).

**The strand weight (decision 0607).** Over each hair texture's opaque texels, the mean `HAIR` (and its share clamped at
4):

| | black under | filled |
|---|---:|---:|
| Rosa | 1.46 (12 %) | 1.09 (0 %) |
| Aldo | 1.39 (7 %) | 1.22 (3 %) |
| Kenji | 1.59 (13 %) | 1.26 (4 %) |
| Giulia | 1.32 (7 %) | 1.15 (2 %) |
| Marco | 1.14 (1 %) | 1.14 (1 %) |
| Luca | 1.12 (1 %) | 1.08 (0 %) |

The model's weight is 1 (decision 0607's white furnace, 0.97-1.02). The black had made the hair's highlights up to half
as bright again as the model's, most where a card was thin.

**The people (lavapipe, 640 × 640, a portrait scene, the same build with the option off and on).** Pixels changed by
more than 4 levels, and their luminance:

| | pixels changed | luminance | 20+ levels darker | 20+ levels brighter |
|---|---:|---:|---:|---:|
| Rosa at 0.83 m | 13 273 | 163.4 → 153.2 | 1 651 | 45 |
| Rosa at 3.3 m | 1 662 | 152.2 → 152.6 | 103 | 71 |
| Rosa at 7.7 m | 472 | 132.7 → 142.0 | 13 | 46 |
| Aldo at 0.83 m | 1 483 | 143.7 → 125.6 | 509 | 1 |
| Giulia at 3.3 m | 827 | 123.0 → 100.9 | 292 | 0 |
| Marco at 3.3 m | 248 | 128.1 → 124.7 | 32 | 15 |
| Amara at 3.3 m | 181 | 19.4 → 37.6 | 0 | 59 |

At a distance the rims are lighter: Rosa's grey outline is lighter at 7.7 m, and Amara's afro loses its black edge.
Close up the change is the strand weight. Rosa's highlights dim, the white blotch at Aldo's black hairline fades, and
Giulia's pale patches on top (what decision 0608 left of them) turn brown again.

**Found: the dark line round the hair close up is not the texture.** Rosa's outline at 0.83 m stays with the fill. It
goes when the hair is unshaded, or when back faces are culled. It stays without the fibre model, SSAO, shadows, sky
reflections, sky ambient or anisotropy. The cards are double-sided, and a back face's normal is flipped towards the
viewer. At the silhouette that points into the head, away from the sun. This is for a next milestone.

**The suite.** New scene `alpha_fill` (group `base`): a card of light strands on black, written to a glTF file in memory
and read back twice, mipmapped as the importer would, at 110, 33, 16 and 8 pixels high against a pale sky. Its mean
colour stock: (188, 186, 178) → (175, 176, 174) → (163, 167, 172) → (156, 162, 169). Filled: (189, 187, 178) at every
size. Nothing else in the suite reads glTF files, and with the option off nothing changes. The suite with the release
template: 328 of 329 scenes identical, release and debug identical everywhere (`gi_cover` 1 level off in 0.08 % of its
pixels, SDFGI's known variation).

## Decision

KEEP, off by default (stock imports unchanged); on for the showcase's people.

Rejected:

* Godot's `fix_alpha_edges` (4 texels) on embedded images. 84-97 % of the hair textures' transparent texels are
  further than 4 texels from an opaque one, so the smaller levels would still average their black.
* Changing the strand weight to divide by the mean alpha (Σ colour / Σ alpha). That is right only for black under
  alpha, and wrong for a texture that is already filled (Marco's, Luca's).
* Filling every image with alpha. An opaque material shows the colour there.

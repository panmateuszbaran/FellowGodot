# 0605 — mipmaps that keep an alpha-tested texture's coverage

Status: **KEEP** (`Image.preserve_alpha_coverage()`; the texture importer's `mipmaps/preserve_alpha_coverage`, off; the
showcase's eyebrows and eyelashes use it) · Branch `fellow/geometry` · Code: `core/io/image.{h,cpp}`,
`editor/import/resource_importer_texture.{h,cpp}`, `showcase/scripts/fellow_person.gd` · Check: the suite's
`alpha_coverage` scene; the showcase's eyebrow texture level by level; a showcase person at 3 m.

## Problem

Milestone 446's close-up of a showcase person showed its eyebrows as thin black strokes. They are cards cut at alpha
0.45 (`FellowPerson.ALPHA_CUT`). Their texture is a full, hairy brow, half transparent on average. Mipmaps average its
alpha, so at each smaller level fewer texels pass the cut. Measured on the brow texture (512 × 512) at 0.45, with 4 × 4
bilinear samples a texel:

| level | size | share drawn of level 0's |
|---:|---|---:|
| 3 | 64 × 64 | 94.5 % |
| 4 | 32 × 32 | 74.3 % |
| 5 | 16 × 16 | 30.2 % |
| 6 | 8 × 8 | 0.0 % |

A few metres away the brows break up, and farther they vanish. Hair cards, eyelashes, grass, leaves and fences do the
same. Godot has no remedy. Unity has "Mip Maps Preserve Coverage" with an alpha cutoff, and Unreal scales alpha
coverage too; both follow Castaño ("Computing alpha mipmaps", 2010).

## Change

* **`Image.preserve_alpha_coverage(alpha_cutoff)`** scales each mip level's alpha so that the share of it above the
  cutoff is level 0's. That share is measured with 4 × 4 bilinear samples a texel, between the texel centres as a GPU
  filters. The scale is found by bisection between 0 and 4 (ten steps, the closest kept), as Castaño's. It takes RGBA8
  and LA8 images, after their mipmaps are generated.
* **The texture importer's `mipmaps/preserve_alpha_coverage`** (off) and **`mipmaps/alpha_coverage_cutoff`** (0.5) do it
  on import, before VRAM compression.
* **The showcase's eyebrows and eyelashes** (`FellowPerson.alpha_coverage`, on): their textures, which come inside the
  people's glTF files, get new mipmaps that keep the coverage at 0.45. This is done once per texture, uncompressed: 512
  × 512 with its levels is 1.4 MB.

## Measurements

**Level by level** (the brow texture at 0.45; the import option gives the same levels as the call):

| level | size | averaged | kept |
|---:|---|---:|---:|
| 1 | 256 × 256 | 102.3 % | 100.1 % |
| 3 | 64 × 64 | 94.5 % | 99.9 % |
| 4 | 32 × 32 | 74.3 % | 99.8 % |
| 5 | 16 × 16 | 30.2 % | 99.1 % |
| 6 | 8 × 8 | 0.0 % | 99.7 % |
| 7 | 4 × 4 | 0.0 % | 105.0 % |
| 8, 9 | 2 × 2, 1 × 1 | 0.0 % | 0.0 % |

The eyelashes' texture behaves alike: averaged 58 % at level 4 and 12 % at level 5; kept 99.6 to 100.6 % down to 16 ×
16, then 103 and 111 % at the next two levels. At the two smallest levels a sparse texture cannot be kept within the
scale's limit of 4. It takes 19 ms for a 512 × 512 texture.

**Rendered** (the suite's `alpha_coverage`: a texture of thin soft strands cut at 0.5 on 0.5 m cards from 1.5 to 24 m,
lavapipe): the share of each card's screen area covered by strands, relative to the nearest card's:

| distance | card | averaged | kept |
|---:|---:|---:|---:|
| 3 m | 51 px | 87.8 % | 93.8 % |
| 6 m | 26 px | 72.6 % | 90.6 % |
| 12 m | 13 px | 60.3 % | 90.0 % |
| 24 m | 6 px | 62.1 % | 74.9 % |

**A person at 3 m** (Aldo, 768 × 768). Only 56 pixels differ between the brows with no mipmaps (level 0 alone, which
draws the true coverage), with averaged mipmaps and with kept ones. Of them:

| eyebrows | dark brow pixels (under 120 of 255) | mean level |
|---|---:|---:|
| no mipmaps | 53 | 40 |
| averaged mipmaps | 37 | 113 |
| kept | 50 | 57 |

The averaged brows break into dashes; the kept ones stay whole.

**Cost.** None when drawing; the levels are the same size. The call costs 19 ms for a 512 × 512 texture, at import or
once at load.

The suite, in two parts of 72 and 36 minutes: 322 of 323 scenes identical to their goldens (the new `alpha_coverage`
among them) and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every release picture
identical to the editor build's; no errors. No other picture changed: the importer's option is off and the call is made
only where it is asked for.

## Decision

KEEP: a texture option, off by default, and a method. The showcase's eyebrows and eyelashes use it.

Rejected: alpha to coverage, which needs MSAA (the showcase uses TAA), and blending the brows. Blended, they keep their
texture's half transparency and nearly vanish against the skin (milestone 446's close-up).

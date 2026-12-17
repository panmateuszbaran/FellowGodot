# FellowEngine — milestone 452 report (the colour under transparent texels in glTF files)

Status: **FINAL** (2026-12-17). Branch `fellow/geometry`. Decision 0610. The cloud container; no GPU.

## What

The showcase's hair cards, eyebrows and eyelashes come from glTF files whose images are black where they are
transparent: 40-62 % of each hair texture, 86 % of the eyelashes. Filtering and mipmaps average colour without regard
to alpha, so that black reached the cards' blended edges. Rosa's white bob had a grey rim, darker a few metres away.
Godot's own fix reaches 4 texels from an opaque texel, and the scene importer never applies it to images inside a glTF
file.

**The change (decision 0610):**

* `GLTFDocument` fills the colour under each texel with alpha under 20 of 255. Each takes the alpha-weighted colour of
  the nearest opaque texels at any distance, from a pyramid of colour sums (push-pull). Alpha is unchanged.
* Only images that a material cuts or blends by (`alphaMode` MASK or BLEND), and no opaque material uses: an opaque
  material shows the colour under alpha 0.
* The scene importer's `gltf/fix_alpha_border` (off) and `GLTFState.fix_alpha_border` at run time.
* The showcase's seven people are imported with it.

## Measurements

**The textures.** The colour drawn where alpha is between 0.1 and 0.9, at the 64 × 64 level, as a ratio of the colour
that should be drawn there (median, and the share more than 20 % too dark):

| | black under | filled |
|---|---:|---:|
| Rosa's bob | 0.53 (79 %) | 0.98 (2 %) |
| Aldo's hair | 0.73 (56 %) | 0.97 (2 %) |
| Kenji's hair | 0.73 (58 %) | 0.97 (3 %) |
| Giulia's ponytail | 0.81 (49 %) | 0.98 (4 %) |
| Amara's afro | 0.89 (33 %) | 0.99 (4 %) |
| the eyelashes | 0.46 (96 %) | 1.00 (0 %) |

42 ms a 1024 × 1024 texture, once at import.

**The strand weight.** Decision 0607 weighs the hair's highlights by each texel's luminance over a level four mipmaps
down. The black pulled those levels down, so the weight rose: Rosa's mean 1.46, Kenji's 1.59, where the model's is 1.
Filled: 1.09 and 1.26.

**The people** (lavapipe, the same build with the option off and on), pixels changed by more than 4 levels:

| | pixels | luminance |
|---|---:|---:|
| Rosa at 0.83 m | 13 273 | 163.4 → 153.2 |
| Rosa at 7.7 m | 472 | 132.7 → 142.0 |
| Aldo at 0.83 m | 1 483 | 143.7 → 125.6 |
| Giulia at 3.3 m | 827 | 123.0 → 100.9 |
| Amara at 3.3 m | 181 | 19.4 → 37.6 |

At a distance the hair's rims are lighter. Close up the highlights dim to the model's weight: the white blotch at
Aldo's black hairline fades, and Giulia's pale patches turn brown again.

**Found: the dark line round the hair close up is not the texture.** It stays with the fill, and goes when back faces
are culled. The cards are double-sided, and a back face's flipped normal at the silhouette points into the head, away
from the light.

**The suite.** New scene `alpha_fill`: a hair card read from a glTF file in memory, stock and filled, at 110, 33, 16
and 8 pixels high. Stock, its colour darkens from (188, 186, 178) to (156, 162, 169). Filled, it stays (189, 187, 178).
The suite with the release template: 328 of 329 scenes identical to their goldens, release and debug identical
everywhere. `gi_cover` was 1 level off in 0.08 % of its pixels, SDFGI's known variation.

## Next

* The hair cards' back faces lit with their front's normal, or a normal across the fibre, so the silhouette is not
  dark.
* On the RTX when the GPU is free again: the exported showcase's first start with the people baked (milestone 451).

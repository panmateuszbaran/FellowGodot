# FellowEngine — milestone 447 report (mipmaps that keep alpha-tested coverage)

Status: **FINAL** (2026-12-16). Branch `fellow/geometry`. Decision 0605. The cloud container; no GPU.

## What

The second giveaway in milestone 446's close-up of a showcase person: eyebrows drawn as thin black strokes, breaking up
farther away. They are cards cut at alpha 0.45 over a hairy, half-transparent brow texture. Each smaller mip level
averages that alpha, so fewer of its texels pass the cut. At 16 × 16 the brow keeps 30 % of its coverage, and from 8 × 8
on it keeps nothing. Hair cards, eyelashes, grass and leaves thin out the same way. Godot has no remedy; Unity
("Mip Maps Preserve Coverage") and Unreal have one, after Castaño.

**The change (decision 0605):**
* `Image.preserve_alpha_coverage(alpha_cutoff)` scales each level's alpha so that the share above the cutoff is level
  0's;
* the texture importer's `mipmaps/preserve_alpha_coverage` (off) does it on import;
* the showcase's eyebrows and eyelashes use it at load.

## Measurements

**The brow texture at its cut**, share drawn of level 0's:

| level | averaged | kept |
|---|---:|---:|
| 32 × 32 | 74 % | 100 % |
| 16 × 16 | 30 % | 99 % |
| 8 × 8 | 0 % | 100 % |
| 4 × 4 | 0 % | 105 % |

**Rendered**, strands on cards (the suite's `alpha_coverage`), coverage relative to the nearest card:

| distance | averaged | kept |
|---:|---:|---:|
| 6 m | 73 % | 91 % |
| 12 m | 60 % | 90 % |
| 24 m | 62 % | 75 % |

**A person at 3 m.** Of 53 dark brow pixels with no mipmaps (the true coverage), averaged mipmaps draw 37 and kept ones
50. The averaged brows break into dashes; the kept ones stay whole.

**Cost:** nothing when drawing; 19 ms per 512 × 512 texture at import or load.

**The suite**, in two parts of 72 and 36 minutes: 322 of 323 scenes identical to their goldens and `gi_cover` 1 level
off in 0.08 % of its pixels (SDFGI's known variation); every release picture identical to the editor build's; no errors.

## Next

The people close up: the skin's overall colour, slightly waxy and orange, against its subsurface scattering's profile.

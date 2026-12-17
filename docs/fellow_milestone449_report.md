# FellowEngine — milestone 449 report (hair lit as its fibres reflect light)

Status: **FINAL** (2026-12-17). Branch `fellow/geometry`. Decision 0607. The cloud container; no GPU.

## What

After the skin (milestones 446-448), the hair was the giveaway of the showcase's people close up. Aldo's black hair was
a flat dark helmet and Rosa's white bob a smooth shell. The cards were lit as surfaces, with Godot's anisotropic GGX
lobe along a flow map, kept dull because a brighter lobe made black hair look like plastic.

A hair fibre reflects light in three ways (Marschner 2003):

* R: off its surface, a white band at the mirror angle along it;
* TT: through it, coloured by the hair (backlit hair glows);
* TRT: off its far side, coloured and shifted the other way.

pbrt-v3 draws hair with this model, made energy-conserving by d'Eon (2011) and Chiang (2016). AAA engines shade hair
cards with such a model; Godot has none.

**The change (decision 0607):**

* The spatial built-ins `HAIR` (the fibres' light: 1 in place of the specular lobe) and `HAIR_TILT`, on all three
  renderers.
* Each light evaluates pbrt's far field averaged over the fibre's width. The longitudinal terms are pbrt's. R is in
  closed form, TT is taken at the offset that sends the light to the eye, and TRT's spread is fitted. The fibres run
  along the anisotropy's binormal, with `ROUGHNESS` their longitudinal roughness and `ALBEDO` their colour.
* `BaseMaterial3D`'s **Hair** group: `hair`, `hair_tilt` (2°), and `hair_strand_contrast` (1: the painted strands
  carry the highlights).
* The showcase's hair cards use it at roughness 0.2.

## Measurements

**The model against pbrt's** (CPU, directions over the sphere, weighted by the reference): 3.5-4.5 % for black to white
hair at β 0.2-0.5, 7-8 % lit from the front at worst. By lobe the error is R 4 %, TT 4 % and TRT 13 %. A colourless
fibre scatters 0.97-1.02 of the light (the reference 1.00). A quadrature over the width needs 16 offsets for the same
accuracy.

**The engine against the model** (thirty cards with fixed fibre directions, the sun in front and behind; median and
worst error over cards above 0.01):

| renderer | in front | behind |
|---|---|---|
| Forward+ | 0.97 %, 3.7 % | 0.27 %, 0.94 % |
| Mobile | 1.8 %, 3.7 % | 0.23 %, 12 % (one dim card) |
| Compatibility | 0.48 %, 2.0 % | 0.23 %, 1.3 % |

**People close up** (TAA, a sun from the front above):

* Rosa's bob shows its strands: high-pass contrast 5.5 → 10.0 levels.
* Aldo's black hair stays black, with a white sheen along its strands.
* On Giulia's slicked-back hair, the band lies as pale streaks on the flat cards over her scalp. Their texture has
  highlights painted in, and they add to it.

**Cost:** not measured (no GPU). About 30 transcendental operations per light and hair pixel, against GGX's 5; only
hair materials pay it.

**The suite**, in two parts of 80 and 39 minutes: 327 of 328 scenes identical to their goldens and `gi_cover` 1 level
off in 0.08 % of its pixels (SDFGI's known variation); every release picture identical to the editor build's; no errors.

## Next

The strands (FellowHair3D) still use hand-sized Kajiya-Kay lobes. Their white hair turned grey in patches close up,
because a single fibre's model lacks the light scattered among many. Next: give the strands this model, with an
estimate of that multiple scattering, so they can become the hair close up. The environment's reflection of hair is
still a surface's.

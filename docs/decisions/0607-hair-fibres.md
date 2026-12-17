# 0607 — hair lit as its fibres reflect light

Status: **KEEP** (`BaseMaterial3D.hair`, off; the showcase's hair cards use it) · Branch `fellow/geometry` · Code:
`scene/resources/material.{h,cpp}`, `servers/rendering/shader_types.cpp`,
`servers/rendering/renderer_rd/shaders/scene_forward_lights_inc.glsl`,
`.../forward_clustered/scene_forward_clustered.glsl`, `.../forward_mobile/scene_forward_mobile.glsl`,
`drivers/gles3/shaders/scene.glsl`, the three renderers' shader setups, `showcase/scripts/fellow_person.gd` · Check:
cards whose fibres point one way each against a CPU model (three renderers); the model against pbrt's on the CPU; the
suite's `hair_fibres` scene (base, `mobile`, `compatibility`); three showcase people close up.

## Problem

Milestones 446-448 removed the skin's giveaways close up. The hair remained one: Aldo's black hair a flat dark helmet,
Rosa's white bob a smooth shell. The showcase lit its hair cards with Godot's anisotropic GGX lobe along a flow map
(decision 0386, milestone 244), tuned dull (`metallic_specular` 0.3, roughness 0.55) because a brighter lobe made black
hair look like plastic.

A hair fibre does not reflect light as a surface does. Light reflects off a cylinder covered in tilted scales: off its
surface as a white band at the mirror angle along it, whatever the angle round it (R); through it, coloured by the hair
(TT: backlit hair glows); and off its far side, coloured and shifted the other way (TRT). Marschner et al. (2003)
described the three lobes; d'Eon et al. (2011) and Chiang et al. (2016) made them energy-conserving, and pbrt-v3 draws
hair with their model. Unreal Engine, Frostbite and Unity's HDRP shade hair cards and strands with such a model. Godot
has none.

## Change

* Two new spatial shader built-ins (fragment, all three renderers). `HAIR` (float) is the fibres' light: at 1 it takes
  the place of the specular lobe, above 1 it brightens them, at 0 the material's own lobe stays. `HAIR_TILT` (float,
  radians, 0.035 unless written) is the cuticle's tilt. Writing either turns the model on. The fibres run along the
  binormal, which `ANISOTROPY_FLOW` turns as it turns the anisotropic highlight's frame; `ROUGHNESS` is their
  longitudinal roughness; `ALBEDO` is their colour, mapped to an absorption by Chiang's formula.
* **The lights** (Forward+'s and Mobile's shared light function, Compatibility's own) evaluate, per light, pbrt-v3's
  far field averaged over the fibre's width. A fibre narrower than a pixel shows that average:
  * the longitudinal terms are pbrt's (d'Eon's, each lobe shifted by its multiple of the tilt);
  * R's azimuthal term is a smooth fibre's, in closed form: a quarter of cos(φ/2) times Fresnel;
  * TT's is taken at the offset across the fibre that sends the light to the eye: Marschner's cubic for the angle,
    solved by Cardano's root, then the exact attenuation and the spread of the outgoing directions there;
  * TRT's is its attenuation at one offset (0.7 of the radius) times a box blurred by a logistic. The box's half-width
    and the logistic's scale are cubic fits in asin(1/η′) to TRT's spread over the width (4-7 % from it at every η′);
  * the rest (TRRT and beyond) is spread evenly round the fibre at that offset.

  No N·L: a fibre is lit from any side, and a card lit from behind lets the light through. Such materials are excluded
  from decision 0005's skip of back-facing shadow lookups. The diffuse light (the light among the fibres) and the
  environment's reflections are the material's, as before.
* `BaseMaterial3D`'s **Hair** group writes the built-ins: `hair` (off), `hair_tilt` (2°), `hair_strand_contrast` (1).
  The contrast takes the painted strands' brightness against their surroundings: the albedo texture four mip levels
  down, clamped to 0-2. Its square becomes `HAIR`, so the highlights fall on the strands rather than on the gaps.
* The showcase's hair cards with a flow map (`FellowPerson.hair_fibres`, on) use it at roughness 0.2. Their
  `metallic_specular` stays 0.3 for the sky's reflection. The afro, which has no flow map, keeps 236's shading.

## Measurements

**The model against pbrt's** (on the CPU; directions every 15° for θ_i and θ_o and every 10° for φ; the reference
averaged over 1 000 offsets; the error weighted by the reference, `|approx - ref|` summed over `ref` summed):

| β | black | brown | blond | white | front-lit (φ < 90°), worst colour |
|---|---:|---:|---:|---:|---:|
| 0.2 | 3.5 % | 4.1 % | 4.3 % | 4.3 % | 6.9 % |
| 0.3 | 3.5 % | 4.1 % | 4.3 % | 4.4 % | 7.1 % |
| 0.5 | 3.6 % | 4.2 % | 4.4 % | 4.5 % | 7.8 % |

By lobe: R 4 %, TT 4 %, TRT 13 %. A colourless fibre scatters 0.972-1.022 of the light it takes over all directions
(white furnace, θ_o 0-75°), the reference 0.997-1.000.

The same far field done instead by a quadrature over the width, with brown hair at β 0.3, is 38.6 % off with 4 offsets,
13.5 % with 8, 4.6 % with 16 and 1.5 % with 32. Matching the model's accuracy takes 16 offsets, each with a Fresnel term
and four exponentials.

**The engine against the model.** Thirty cards under one sun, each with its fibres one way (`BINORMAL`), `HAIR` 1, in
three colours, nothing else lit and a linear tone map. Each card's light is taken as its picture with `HAIR` 1 minus its
picture with `HAIR` 0 and `SPECULAR` 0 (the diffuse alone), then compared with the model for that card's directions.
The sun was in front (R and TRT) and behind (TT, at 0.15 of the energy so nothing clips). The table counts cards above
0.01 of the light's irradiance; Compatibility's colours are decoded from sRGB by its approximate curve, as it decodes a
material's:

| renderer | in front: median, worst | behind: median, worst |
|---|---|---|
| Forward+ | 0.97 %, 3.7 % | 0.27 %, 0.94 % |
| Mobile | 1.8 %, 3.7 % | 0.23 %, 12 % |
| Compatibility | 0.48 %, 2.0 % | 0.23 %, 1.3 % |

The rest is the 8-bit pictures' rounding: the worst cards are the dimmest. Mobile's 12 % is one card at 0.02.

**People close up** (512 × 512, TAA, a sun from the front above; boxes inside the hair, levels of 255):

* Rosa's white bob: the strands' contrast (a high-pass standard deviation) goes from 5.5 to 10.0 levels, its mean from
  177 to 206. The smooth shell becomes strands.
* Aldo's black hair stays black (mean 59 → 67) with a band of white sheen along its strands.
* Giulia's slicked-back brown hair shows the sun's band as pale streaks where its cards lie flat over the scalp. The
  cards' texture has highlights painted in, and they add to it.

At roughness 0.3 the band spread over those flat stretches; 0.2 is the low end of human hair's range. A first version
scaled the fibres by F0 (`SPECULAR` 0.5 for a fibre's own). That needed the cards' `metallic_specular` at 0.5, and the
sky's reflection at that F0 and roughness 0.2 turned black hair blue-grey at 3 m. The fibres now take `HAIR` alone.

**Cost.** Not measured: there is no GPU here. Per light and pixel the model takes four longitudinal terms (an
exponential and a logarithm each), three Fresnel terms, two cube roots, an arcsine, an arccosine and six more
exponentials: about 30 transcendental operations, where GGX takes about 5. Only hair materials pay it; other materials
compile as before.

The suite, in two parts of 80 and 39 minutes: 327 of 328 scenes identical to their goldens (the new `hair_fibres` in
`base`, `mobile` and `compatibility` among them) and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known
variation); every release picture identical to the editor build's; no errors. No other picture changed: a material that
writes neither built-in compiles as before.

## Decision

KEEP. A material feature, off by default; the showcase's hair cards use it.

Rejected:

* A quadrature over the fibre's width: 16 offsets for the same accuracy.
* The fibres scaled by F0: it tied them to the sky's reflection.
* FellowHair3D's Kajiya-Kay lobes: their sizes are set by hand (decision 0427 divided them by five), and they have no
  light through the fibres in the right direction.

Limits:

* The environment's reflection of hair is still GGX's, about the anisotropy's bent normal, not the fibres' integral
  over the sky.
* Cards with highlights painted into their texture show them twice.
* FellowHair3D's strands keep their own lobes.

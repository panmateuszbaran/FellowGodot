# FellowEngine — milestone 450 report (the hair cards' fibres along their traced strands)

Status: **FINAL** (2026-12-17). Branch `fellow/geometry`. Decision 0608. The cloud container; no GPU.

## What

Milestone 449 lit the showcase's hair cards as fibres, which run along the direction the hairstyle's flow map gives.
That direction comes from the texture's structure tensor. Its sign is arbitrary, and it is wrong where the tensor is
unsure or a card's UV island is mirrored. The dull anisotropic highlight before had hidden this. The fibres' white band
did not: pale patches with the cards' edges for borders on Giulia's hair close up, her brown hair bleached at a few
metres, Kenji's dark hair grey.

**The change (decision 0608, the showcase only):**

* The strands traced over each person's hair cards (`<name>_hair.json`, the guides FellowHair3D's strands grow from)
  give the direction instead.
* Each hair vertex's tangent is turned along its four nearest guide segments, averaged twice with its neighbours. This
  is done on a copy of the mesh, once per hairstyle.
* The flow map is kept where a person has no guides file.

## Measurements

**The fields at the meshes' vertices** (`tools/fellow_characters/fibre_field_check.py`):

| hairstyle | off its neighbours by > 60°: flow map → traced | flow map vs traced: > 45° |
|---|---|---:|
| Aldo | 110 → 2 | 14 % |
| Giulia | 140 → 9 | 13 % |
| Kenji | 572 → 22 | 32 % |
| Luca | 32 → 2 | 5 % |
| Marco | 185 → 4 | 23 % |
| Rosa | 66 → 9 | 9 % |

**The pictures** (0.55 m, TAA, against the GGX baseline):

* Giulia: 4 750 → 952 pixels brightened by more than 40 levels; the mean change falls from +26 to +6 levels.
* Aldo: his band runs whole across the top of his head.
* Rosa: about as before.
* Close up (0.32 m), the cards' edges are gone from the highlight. In the cast at a few metres, Giulia's hair is brown
  again.

**Cost:** 105-494 ms once per hairstyle (the editor build on the cloud's CPU); an uncompressed copy of the hair mesh.
The suite does not draw the showcase; no engine code changed.

## Next

The people's hair cards now take milestone 449's model without its artefacts. What remains close up:

* the strands (FellowHair3D), whose white hair turns grey in patches (their occlusion terms);
* the eyes, whose cornea the showcase cuts away, so they never show a catchlight.

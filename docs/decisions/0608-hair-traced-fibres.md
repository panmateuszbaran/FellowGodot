# 0608 — the hair cards' fibres along their traced strands

Status: **KEEP** (`FellowPerson.hair_traced_fibres`, on) · Branch `fellow/geometry` · Code:
`showcase/scripts/fellow_person.gd` (`_traced_fibres`), `tools/fellow_characters/fibre_field_check.py` · Check: the two
fields on six hairstyles' meshes; three people close up and the cast at a few metres (`tools/person_look.gd`).

## Problem

Decision 0607 lit the showcase's hair cards as fibres. The fibres run along the binormal, which the hairstyle's flow map
turns (decision 0386, milestone 244). The flow map holds the direction across the painted strands, taken from the
texture's structure tensor. That direction's sign is arbitrary, and it is wrong where the tensor is uncertain or where a
card's UV island is mirrored. Godot's anisotropic GGX, dull, had hidden that. The fibres' white band follows the
direction exactly, so close up it lay on Giulia's hair as pale patches with the cards' edges for borders. At a few
metres her brown hair looked bleached and Kenji's dark hair grey.

The people's hair has a better source. `hair_guides.py` (milestone 244) traces the texture's strands over the mesh into
3D guides, from roots to tips, for FellowHair3D's strands. They are written next to each person as `<name>_hair.json`.

## Change

`FellowPerson._traced_fibres` (`hair_traced_fibres`, on) runs where a hair card's material has `hair` on and the
person's guides file exists. It makes a copy of the mesh, once per hairstyle, in which the hair surface's tangents are
turned so that the binormal runs along the strands:

* each vertex takes its four nearest guide segments within 3 cm (a hash of cells 3 cm wide), weighted by the inverse
  square of their distance;
* the directions are averaged twice with the vertex's neighbours along the triangles' edges: a few vertices had taken
  their guides from a layer above or below;
* each vertex's tangent becomes the direction in its surface crossed with the normal, w 1, so that Godot's binormal
  (normal × tangent) is the direction;
* the material's flow map is dropped.

Below half the vertices near a guide, or without the guides' file, the flow map stays. The guides are generated under
Blender and are not in the repository. The copy has no LODs: the importer's are not readable from an `ArrayMesh`.

## Measurements

**The fields** (`fibre_field_check.py`: both fields at the meshes' vertices, the flow map's as Godot's frame takes it
from the UV map; the afro has no flow map and keeps 236's shading):

| hairstyle | vertices | off its neighbours by > 60°: flow map | traced | flow map vs traced: median, > 45° |
|---|---:|---:|---:|---|
| Aldo (short04) | 983 | 110 | 2 | 16°, 14 % |
| Giulia (ponytail01) | 3 902 | 140 | 9 | 8°, 13 % |
| Kenji (short01) | 3 050 | 572 | 22 | 30°, 32 % |
| Luca (short03) | 1 034 | 32 | 2 | 7°, 5 % |
| Marco (short02) | 1 794 | 185 | 4 | 18°, 23 % |
| Rosa (bob02) | 1 688 | 66 | 9 | 7°, 9 % |

Before the averaging, 60, 120 and 122 of Aldo's, Rosa's and Giulia's vertices disagreed with their neighbours.

**The pictures** (512 × 512 at 0.55 m, TAA, a sun from the front above; pixels against decision 0607's GGX baseline):

| person | brightened by > 40 levels: flow map | traced | by > 80: flow map | traced |
|---|---:|---:|---:|---:|
| Giulia | 4 750 | 952 | 1 316 | 378 |
| Aldo | 444 | 1 357 | 9 | 245 |
| Rosa | 5 719 | 5 085 | 109 | 43 |

Giulia's pale patches go, and her hair's mean change falls from +26 to +6 levels. Aldo's band now runs whole across
the top of his head. Close up (0.32 m) the cards' edges no longer show in the highlight. In the cast at a few metres
Giulia's hair is brown again.

**Cost.** Once per hairstyle when the person is dressed: 105 ms (Aldo, Rosa) to 494 ms (Giulia) on the cloud's CPU in
the editor build. Memory: an uncompressed copy of the hair mesh (Giulia's 3 902 vertices).

The suite does not draw the showcase, and no engine code changed.

## Decision

KEEP. The showcase's hair cards take their fibres' direction from their traced strands.

Rejected:

* Fixing the flow maps' signs: the sign is not all of it. A tenth to a third of the vertices are more than 45° off.
* No averaging: 3-7 % of the vertices pointed across their neighbours (60-122 a hairstyle).

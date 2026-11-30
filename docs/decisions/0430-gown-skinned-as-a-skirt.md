# 0430 — Giulia's gown skinned as a skirt, its sleeves' drapes partly from the chest

Status: **KEEP** (the showcase) · Branch `fellow/geometry` · Showcase: `showcase/scripts/fellow_person.gd`
(`skirt_weights`, `SKIRT_GARMENTS`, `skirt_leg_top`, `skirt_leg_hem`, `skirt_band`, `skirt_shin`, `drape_body`,
`DRAPE_LENGTH`, `_skirt_weights()`) · Tools: `showcase/tools/person_look.gd --skirt=0`, `--skirt_set=` · Check:
`person_look.gd` on lavapipe (960 × 540) and on the RTX 5070 Ti laptop (1080p), Giulia walking, from the front and
the side · Figure: `docs/showcase/giulia_gown_m290.jpg`

## Problem

Decision 0428 noted "dark streaks" on Giulia's yellow gown. Looked at walking (milestone 287's pictures and new ones),
the gown was broken: the thigh of the leading leg showed through a long gap in its front, the boot came through its
hem, and the hanging sleeves swung out at the hips like wings (the "streaks" were their shaded undersides).

The gown is MakeHuman's `elvs_goddess_dress6` (decision 0394): a T-shaped robe, its front and back panels open at the
sides from the sleeves' ends to the hem, the sleeves hanging 30 cm below the forearms. MPFB fits a garment's weights
from the body under it, so the skirt was skinned as trousers — between the hips and the knees each side to its own
thigh (0.5 / 0.48 of the weight in each band, the hips 0.02), below the knees to the shins — and the drapes rigidly to
the forearms (`hair_guides_glb.py`'s glTF reader on `giulia.glb`: 14 314 vertices, 28 039 triangles, their weights by
height). Walking, the panels over each leg went their own ways and parted; a drape swung with its forearm.
Rosa's and Amara's full skirts and Aldo's habit are wide enough that the same weights do not show.

## Change

`FellowPerson._skirt_weights()`, for the garments in `SKIRT_GARMENTS` (the gown), when a person is dressed — once per
mesh, its skin buffer rewritten in place (`RenderingServer.mesh_surface_update_skin_region`: the LODs, the blend
shapes and every person wearing the mesh keep it), from the binds' rests in the mesh's space:

* **the skirt** (vertices mostly on the body and legs, below the hips): each side follows its own thigh
  (`skirt_leg_top`, `skirt_leg_hem`: 1, none of the hips'), across the middle the share goes from one thigh to the
  other within `skirt_band` (6 cm) of it, and from the knees down a growing share of the shins' (`skirt_shin`, 0.6 at
  the floor); blended into the garment's own weights over the hips (from 5 cm above their joints to 10 cm below). The
  four heaviest bones kept, normalised;
* **the sleeves' drapes** (vertices mostly on the arms): below the forearm (at rest) a share hangs from the upper
  chest instead, growing to `drape_body` (0.8) at 30 cm below it (`DRAPE_LENGTH`).

## Checks

On lavapipe, the walk's four phases from the front and the side, `--skirt_set` varied:

| | the front | the side |
|---|---|---|
| the gown's own weights | the thigh through a gap (two phases), the boot through the hem | the thigh through the front, the drapes as wings |
| the thighs' share 0.35 → 0.85 down the skirt, the hips the rest; the middle 16 cm | a gap in every phase, longer: the thigh outruns the panel over it | as before |
| 0.8 → 1; the middle 20 cm | a gap in three phases | the thigh in one |
| 1; the middle 12 cm, the shins 0.35, the drapes 0.5 | closed in every phase | closed in front; the boot behind the hem |
| **1; the middle 12 cm, the shins 0.6, the drapes 0.8** | closed in every phase | closed; the drapes hang by the body |
| the same, the drapes 0 | | a drape sticks out behind at the hip, another behind the shoulder |

On the RTX at 1080p (six phases each, the figure): with its own weights the gap shows in two phases from the front, the
boot through the hem in two, the thigh and the wings from the side; with the new ones none of them. What is left: from
the side, in some phases the near boot shows in the open side by the hem (the gown's own opening, as before).

The rewrite takes 150 ms once (the editor build on the cloud's two-core machine; the crowd dresses its people at
load).

## Decision

KEEP: the showcase's gown no longer parts over the legs or swings its drapes out. The rewrite is the showcase's
(`fellow_person.gd`): it works on any skinned garment's buffer, and `SKIRT_GARMENTS` names the gown alone; the other
long garments keep their weights. A gown simulated as cloth (`FellowCloth3D.follow_skin`, as the crowd's robes,
decision 0351) would hang and swing truly, but its 14 000 vertices are thirty times a robe's particles.

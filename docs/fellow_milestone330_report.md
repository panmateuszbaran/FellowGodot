# FellowEngine — milestone 330 report (hair strands in locks and frizz)

Status: **FINAL** (2026-12-06). Branch `fellow/geometry`. Decision 0482. Lavapipe for the pictures, the RTX for the cost.

The owner asked whether the strand renderer is good enough for the people's hair. It is: decisions 0418-0429 draw
strands of their true width with their coverage added up, lit by every light, fogged, in the depth buffer and the
motion vectors, at 1.14-1.4 times the ribbons' frame. What the people lack is the hair itself — their strands are
traced from MakeHuman's painted cards, a shell over the cards — and two operations every grooming tool has:

* **Decision 0482**: `FellowHair3D.clump` (each strand drawn towards its own guide along its length: locks gathering at
  the tips) and `frizz`, `frizz_frequency` (each strand waved across itself, growing towards its tip, its direction
  too: stray strands, the band of light broken up). The same expressions in the ribbons and the strand rasterizer; 0 by
  default.

## Checks

* Lavapipe, `hair_check.gd --render_mode=strands` (`docs/showcase/hair_clump_frizz_m330.jpg`, top): clump 0.7 gathers
  the check head's tips into locks; frizz 6 mm waves its lower half into stray strands. Its tests pass.
* The showcase's Giulia, `person_look.gd --view=hair --strands=2` (bottom): clump barely shows (her guides lie 1.5 cm
  apart on her cards' surface, the darkened cards fill the gaps), frizz softens her hair into felt. A real groom is
  what the people's hair needs — authored, or reconstructed from a portrait (SAFE-Hair, NeurIPS 2026: 32 768 strands
  from one photo; its weights non-commercial).
* RTX, `strands_bench.gd` (four heads of 10 000 strands, close and as a group; job m330b): clump 0.7 and frizz 6 mm
  cost nothing close up (the strands 3.08 ms, the ribbons 2.34-2.35) and under 0.1 ms as a group.
* The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one
  level; `hair` and `hair_strands` exact).

## Next

1. A groom for one of the people: SAFE-Hair on the RTX from a portrait (the owner's permission to download its
   checkpoint, its curl bank, USC-HairSalon's head and a PyTorch environment asked for), converted into FellowHair3D's
   guides on a MakeHuman head — outside git (non-commercial).
2. Strands as the default for the people seen close (the player, the conversations): the ribbons' cost against the
   strands' at the cast's distances, once a groom is better than the cards.

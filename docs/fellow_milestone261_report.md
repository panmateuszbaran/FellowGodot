# FellowEngine — milestone 261 report (the hair's shading tried and rejected)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0402 (REJECT).

The people's hair is MakeHuman's painted shell under decision 0386's anisotropic highlight: close up, a helmet. Two
shaders over the shell were tried on the RTX (`person_look.gd` at 1080p, four people, from the front and from behind):

* **Two shifted highlights** (Kajiya and Kay's strands, Scheuermann's white and coloured lobes, jittered per strand):
  white blotches on the crowns where the flow maps turn, white bands along curly hair — what decision 0386 had found
  on traced cards.
* **A frayed outline** (the coverage broken by a noise across the strands where the hair turns from the view): a
  translucent grey fringe, the hair thinner rather than finer.

Both worse than the band; the shader is taken out. `person_look.gd --view=hair` (from behind and above) stays.
Hair that reads as strands needs its strands rendered with their coverage, or authored cards.

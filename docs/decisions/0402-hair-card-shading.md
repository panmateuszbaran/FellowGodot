# 0402 — The people's hair cards shaded as strands: two shifted highlights, a frayed outline

Status: **REJECT** (both; the showcase keeps decision 0386's anisotropic highlight) · Branch `fellow/geometry` · Code
(taken out): `showcase/people/hair.gdshader`, `showcase/scripts/fellow_person.gd` (`hair_shading`) · Kept:
`showcase/tools/person_look.gd --view=hair` (the head from behind and above) · Check: `person_look.gd` on the RTX at
1080p, Marco, Giulia, Rosa and Amara, the views face, hair and key, the hair as before and as tried

## Problem

The people's hair is MakeHuman's painted shell: a smooth helmet with a painted strand texture, lit by decision 0386's
anisotropic GGX highlight along each hairstyle's flow map. Seen close, it reads as a helmet: its outline is a clean
curve, its light one band.

## Tried

* **Two shifted highlights** (Kajiya and Kay's strand lighting, Scheuermann's two lobes: a white one shifted towards the
  tips, a broader one in the hair's colour shifted towards the roots, sparkling), each strand's highlight jittered by a
  noise across the flow, the diffuse light wrapped, a glow against the light. On the RTX: white blotches on Marco's and
  Giulia's crowns (the narrow lobe where the flow maps turn and at their seams), Rosa's bob flatter, white bands along
  Amara's curly hairline — as decision 0386 had found on cards traced from the guides. Worse.
* **The outline frayed**: decision 0386's light kept, the coverage broken by a noise across the strands where the hair
  turns from the view (from 1 − |N·V| of 0.45, and 0.3 stronger). At 0.9 m the outline became a translucent grey-blue
  fringe — the sky through it, the noise too coarse to read as strands and too fine to read as wisps — and the hair
  looked thinner, not finer. Worse.

## Decision

REJECT both. As decision 0386 concluded, hair that reads as strands at these distances needs its strands resolved
(rendered with their coverage, not dithered or faked in a shell's texture) or authored cards; a shader over the painted
shell does not get there.

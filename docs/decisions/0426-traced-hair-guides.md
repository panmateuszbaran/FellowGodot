# 0426 — The people's traced hair guides: the head fitted, ponytails tied, the strands held to the head

Status: **KEEP** (the tracer, `FellowHair3D.hold_distance`) · **the strands stay off in the showcase** · Branch
`fellow/geometry` · Code: `tools/fellow_characters/hair_guides.py` (the head's sphere fitted, both ways, ties, denser
roots), `hair_guides_glb.py` (new: the guides traced from a `.glb` alone), `make_characters.py`,
`modules/fellow_fluid/fellow_hair_3d.{h,cpp}` (`hold_distance`), `showcase/scripts/fellow_person.gd`
(`strand_rasterized`, `strand_simulated`, `STRAND_HOLD`; the cards cut by their alpha under rasterized strands),
`showcase/tools/person_look.gd` (`--strands=2`, `--strand_sim=0`), `showcase/.gitignore` · Check: `person_look.gd` on
lavapipe (`--view=hair`, `--view=face --light=key`), the guides plotted

## Problem

Decision 0386 traced each showcase person's MakeHuman hair into strand guides and left the strands off: at the
showcase's distances FellowHair3D's ribbons dithered their coverage into a haze. Decision 0418's strand rasterizer
resolves the coverage without dithering, so the question came back: do the people look better with their hair as
rasterized strands? The guides live on the laptop (made by `make_characters.py` in Blender); this milestone ran in the
cloud without the GPU.

## Change

**The guides from the `.glb` alone.** `hair_guides_glb.py <name>.glb` reads what the tracer needs from the exported
person — the hair mesh (named after the person's hair in `people.json`) and its texture, the body's vertices and
normals, the head bone's rest — and traces the guides without Blender (numpy, scipy and Pillow: a k-d tree of the
triangles and exact point-triangle and ray tests in place of Blender's BVH). The `<name>_hair.json` files stay out of
git (`showcase/.gitignore`).

**What the pictures showed first** (Giulia's ponytail from behind, `--view=hair`, the traced guides of milestone 244):

* rasterized strands over the cards: blue-white streaks — the cards are blended after an opaque depth pre-pass, the
  strands composited before the transparent pass write their depth where they cover half a pixel, so the cards there
  were not drawn and the colour under the strands was the sky's (the pre-pass writes no colour);
* with either renderer: a sheet of strands over the nape and the ear, a fan out of the tie, and little hair on top
  (the cards showing through).

The guides plotted (`docs/showcase/hair_guides_m286.jpg`: the strands placed between them at rest, milestone 244's
above, this one's below, the head's sphere in blue) explained the second:

1. **The head's sphere** (`head_center` + 0.085 m along the head bone, radius 0.085 m) stood 3 cm above Giulia's
   crown. The tracer keeps a guide out of that sphere: on top every guide was pushed out of the hair at its first step
   and ended there (95 of 301 stopped at "the surface's edge" after one step — the red stubs radiating from the top).
   Now a sphere is fitted to the scalp (the root candidates), its radius their tenth percentile (Giulia 0.0745 m, Marco
   0.076, Rosa 0.070); it is also the strands' collider.
2. **The direction.** A guide went from its root the way the flow pointed downwards. A ponytail's strands run up to
   its tie: the nape's and the sides' guides went down to the nape instead (174 of 281 ended at the nape's height).
   Now each guide is traced both ways and the downward one kept unless the other ends 3 cm lower or more.
3. **The tie.** The painted flow converges at the tie; walking along it, gravity and the steps' inertia carried the
   guides past it and on down the shell below it. The hair mesh's connected pieces that hang well below the head (more
   than 2.2 head radii below its centre: the tail) are now entered only at their top: a guide within 6 cm of a tie and
   going its way is steered to it, at it (within 2 cm of the hanging piece's top and 8 mm of it) it goes on down the
   tail, and a step onto the tail elsewhere (it lies 1 cm behind the nape) ends the guide. Giulia: 77 guides reach the
   tail (23 before), 31 end at the nape (174).
4. **The roots.** The body's head has a vertex every 1.5 cm or so, about as many as the guides asked for: the
   farthest-point sampling took nearly all of them. The candidates are now the vertices and the points between each and
   its four nearest.

5. **Under the cards.** The guides lay 2-8 mm under the hair's surface (milestone 244: the hair's inner layers). The
   cards are opaque there (their depth pre-pass for the ribbons, their alpha scissor under the rasterized strands): the
   strands under them were hidden, but for the fringe's ragged edge — Marco's and Rosa's faces showed their cards and
   a few strands at the hairline. The guides now lie 1-3 mm above the surface (`trace(above=...)`; `None`: as before).

**`FellowHair3D.hold_distance`** (m, 0: off). Simulated, the long traced strands — from the forehead over the crown to
the tie and down the tail — slid over the head as it walked: tufts stood up from the crown, and the strands on top
crossed in clumps. Each guide's points from the root on, while their styled shape lies within `hold_distance` of the
scalp's sphere, now move with the head as styled; the next three blend into the simulation. The showcase uses 5 cm
(the fitted sphere is small: at 3 cm none of Rosa's guides was held whole); the hair on the head stays as styled, a
ponytail's tail and a bob's ends swing.

**The showcase** (`fellow_person.gd`): `strand_rasterized` draws the people's strands with the rasterizer
(`render_mode` STRANDS), their cards then cut by their alpha (alpha scissor at 0.5, darkened as before: the inner layer
under the strands); `strand_simulated` off keeps the traced shape; `STRAND_HOLD` 5 cm. `person_look.gd --strands=2`,
`--strand_sim=0`. `strand_hair` stays off.

**`person_look.gd` on lavapipe wants `--fixed-fps 60`.** At the renderer's own pace (2-3 s a frame) every frame
advanced that much game time: the clouds' shadows (`rendering/fellow/post/clouds/shadows`, 10 m/s of wind) moved tens of
metres between pictures — a face lit in one, shaded in the next, the cards and the strands compared under different
skies — and the walking clip carried the head 0.3 m between the hair's 50 ms steps (strands flung out). Its usage says
so now; earlier person_look comparisons taken without it may have compared under different cloud shadows.

## Checks (lavapipe, 960 × 540)

The guides of six people plotted before and after (strands placed between them as FellowHair3D places them, at rest):
Marco's, Aldo's and Rosa's tops covered (they were bare: the stubs), Luca's and Kenji's fuller; Amara's afro is a
tangle both ways (curly hair has no flow to follow: no strands for it).

Rendered (`person_look.gd`, `--fixed-fps 60`, 1.5 s of the walk; figure `docs/showcase/hair_strands_people_m286.jpg`):

* **Giulia from behind** (`--view=hair`, the sun from behind her right): with milestone 244's guides (under the hair's
  surface) the strands hide under the cards but for a fan out of the tie and a few strands across the head; with
  this milestone's the ponytail is drawn by strands, gathered at the tie and hanging as the cards' tail does, the
  side of the head lighter than the cards where the sun reaches it. Before the cards were cut by their alpha, the
  strands showed blue-white streaks (the sky's colour under them, above).
* **The faces** (`--view=face --light=key`: a low key light from the side, a light behind): Giulia's slicked-back hair
  much as the cards draw it, but for the strands at her temple catching the key light; Marco's black short hair and
  Rosa's grey bob drawn by strands 3-4 times lighter than their cards (Marco's reads blond, Rosa's cream), the darker
  cards showing between the strands' clumps — patchy. `specular_strength` 0.15 instead of 0.5 changed it little: the
  difference is in the strands' diffuse light against the cards' (the cards render far darker than their texture's
  colour under that light, the strands lighter) — not resolved here.

## Decision

KEEP the tracer's fixes, `hair_guides_glb.py` and `hold_distance` (FellowHair3D's default unchanged: 0; the regression
suite exact). The showcase's strands stay off: the guides now follow the people's hairstyles (the tops covered,
Giulia's ponytail tied) and the strands are drawn where the cards would show them, but at the people's scale they are
patchier than the painted cards and their light does not match the cards'.

Next: the hair model's light against a matte surface of the same colour (a card and a strand side by side under one
light: the strands lighter by 3-4 here); the strands between guides of very different lengths (each resampled to the
same number of points, a 20 cm guide and a 45 cm one meet badly); the roots triangulated in place of each guide's two
nearest (tried in Python: the parting test then dropped half the triangles on top — the guides need interpolating by
length first). Amara's afro has no flow to trace (curly hair): no strands for it.

# FellowEngine — milestone 286 report (the people's hair guides traced again)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0426. Run on lavapipe alone (no GPU).

The question left by milestones 278-285: with the strand rasterizer resolving the strands' coverage, do the showcase's
people look better with their hair as strands? Gap analysis m283 noted that their traced guides lived on the laptop;
`hair_guides_glb.py` now traces them in the cloud from each person's `.glb` (no Blender), and the first pictures showed
that the guides, not the renderer, were what failed.

* **The tracer** (`tools/fellow_characters/hair_guides.py`), five fixes, each found in the guides' plots
  (`docs/showcase/hair_guides_m286.jpg`: the strands between the guides at rest, milestone 244's above, 286's below,
  the head's sphere in blue):
  1. the head's sphere fitted to the scalp — the head bone's estimate stood 3 cm above Giulia's crown, and the tracer
     keeps the guides out of it: every guide on top ended at its first step (95 of 301);
  2. each guide traced both ways from its root, the downward one kept unless the other ends 3 cm lower — a
     ponytail's strands run up to its tie;
  3. the tie: the hair mesh's pieces hanging well below the head (the tail) entered only at their top; a guide near
     the tie and going its way steered into it and on down the tail (77 of Giulia's guides reach the tail, 23
     before; 31 end at the nape, 174 before), a step onto the tail lying over the nape ends a guide;
  4. the roots spread evenly (the body's head has about as many vertices as the guides wanted);
  5. the guides 1-3 mm above the hair's surface, not 2-8 mm under it: the cards are opaque there and hid them.
* **`FellowHair3D.hold_distance`** (0: off): a guide's points lying on the head (within the distance of its sphere,
  from the root on) move with it as styled; only what hangs swings. Simulated without it, the traced strands slid
  over the walking head (tufts on the crown).
* **The showcase**: `FellowPerson.strand_rasterized` (the strands drawn by the rasterizer; the cards under them cut by
  their alpha — blended after a depth pre-pass they were hidden where the strands write their depth, the sky's colour
  showing there), `strand_simulated`, `STRAND_HOLD` 5 cm; `person_look.gd --strands=2`, `--strand_sim=0`.
  `strand_hair` stays off.
* **The pictures** (`person_look.gd`, `--fixed-fps 60`; `docs/showcase/hair_strands_people_m286.jpg`): Giulia's
  ponytail from behind is tied and hangs as strands, without milestone 244's sheet over the nape, fan at the tie and
  bare top; but Marco's black hair and Rosa's grey bob are 3-4 times lighter as strands than as cards, and patchy (the
  darker cards between the strands' clumps). The strands stay off.
* **`person_look.gd` needs `--fixed-fps 60` on lavapipe**: at 2-3 s a frame the clouds' shadows moved tens of metres
  between pictures (a face lit in one, shaded in the next) and the walk carried the head 0.3 m between the hair's
  steps.
* The regression suite: 49 of 49 exact (`hold_distance` off by default; only the showcase gives `guide_shapes`).

## Next

1. The hair model's light against a matte surface of the same colour (a card and a strand side by side under one
   light): the strands came out 3-4 times lighter than the people's cards, and `specular_strength` was not the cause.
2. The strands between guides of very different lengths (interpolated by length, not by the guides' own fractions),
   then the roots triangulated so the strands cover the head without gaps.
3. On the RTX: `strands_bench.gd`, and the people with `strand_hair` and `strand_rasterized` at play distances.

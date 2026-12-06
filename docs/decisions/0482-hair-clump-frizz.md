# 0482 — Hair strands gathered into locks and frizzed (FellowHair3D.clump, frizz)

Status: **KEEP** (node properties, 0 by default: nothing changes) · Branch `fellow/geometry` · Code:
`modules/fellow_fluid/fellow_hair_3d.{h,cpp}` (`clump`, `frizz`, `frizz_frequency`; the ribbons' vertex shader; the
strand rasterizer's set block), `servers/rendering/renderer_rd/shaders/effects/fellow_strands.glsl` (`strand_at()`),
`servers/rendering/renderer_rd/effects/fellow_strands.h` · Check: `bench/hair_check.gd --render_mode=strands --clump=
--frizz= --spread=` and `showcase/tools/person_look.gd --strands=2 --clump= --frizz=` on lavapipe; the regression suite

## Problem

The owner asked whether the strand renderer (decisions 0418-0429) is good enough for the people's hair. The renderer
is; the hair it is given is not. FellowHair3D draws each strand between three guides with a share (`spread`) fixed
along its whole length: strands spread evenly between their guides from root to tip lie as a smooth shell, where real
hair parts into locks and strays at its tips. Grooming tools (Blender's hair curves, Houdini, XGen; what Unreal's
grooms are authored with) have both as standard operations — clumping and frizz — and FellowHair3D had neither.

## Change

* **`clump`** (0-1): each strand's weights on its two other guides scaled by 1 − clump × t along it (t 0 at the root,
  1 at the tip): spread between its guides at the root, drawn towards its own guide towards the tip — the guides become
  the locks' centres.
* **`frizz`** (m) and **`frizz_frequency`** (3 waves a strand): each strand waved across itself, perpendicular to its
  direction, by up to `frizz` at its tip (frizz × t², two sines on two axes with phases from the strand's seed, the
  second 1.31 times as fast); the strand's direction gets the wave's derivative too, so its highlights break up with it.
  The strands' bounding box grows by 1.5 × frizz.

Both are the same expressions in the ribbons' vertex shader and in the strand rasterizer's `strand_at()` (its points
pass); the guides, their simulation, the hair's self-shadow (made from the guides) and the grass are unchanged. At 0
the strands are placed exactly as before.

## Measurements

Lavapipe, `hair_check.gd --render_mode=strands` (the check's head, 10 000 strands of 160 combed guides, the sun from
behind, TAA; `docs/showcase/hair_clump_frizz_m330.jpg`, top row): with `spread` 1, clump 0.7 gathers the tips into
locks with the shoulders seen between them; frizz 6 mm on top waves the lower half into stray strands and breaks the
smooth band of light. The check's own tests pass with both (lengths, the scalp, the head's turn, the wind).

The showcase's people (`person_look.gd --person=giulia --view=hair --strands=2 --strand_sim=0`, bottom row): clump
0.7 barely shows — the guides traced from Giulia's MakeHuman cards lie 1.5 cm apart on the cards' surface, and the cards
drawn under the strands (darkened, decision 0426) fill the gaps between her locks with hair of the same colour; frizz
8 mm softens the outline and the surface, more like felt than hair. Locks and frizz need guides that are a hairstyle's
own (a groom), not a card's shell.

GPU time, RTX 5070 Ti laptop, job m330b (`strands_bench.gd` at 1080p: four heads of 10 000 strands, the ribbons and
the strands alternating in one process; three runs of two rounds each, interleaved; medians of the frame's GPU time):

| | without | clump 0.7, frizz 6 mm |
|---|---|---|
| the ribbons, close | 2.34 ms | 2.35 |
| the ribbons, as a group | 1.97 | 2.10 (1.91-2.65) |
| the strands, close | 3.08 | 3.08 |
| the strands, as a group | 2.14 | 2.22 |

Close up the same; as a group within 0.1 ms (the frizzed strands cover a little more of the screen).

The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one
level; `hair` and `hair_strands` exact).

## Decision

KEEP: the two operations a groom needs and the strands lacked, free when unused. They do not make the showcase's
traced hair better; a real groom (authored, or reconstructed from a portrait, as SAFE-Hair does) would use them.

# 0618 — The strands on the RTX: the fibres' cost, the people close up

Status: **MEASURED** (no change to the engine; the showcase's strands stay off) · Branch `fellow/geometry` · Code:
`benchmarks/project/bench/strands_bench.gd` (`--hair_modes`) · Job m460a on the RTX 5070 Ti laptop (wip/m460,
c4b4da73bf: milestone 459 and the bench's option), 1920 × 1080 and 1280 × 720.

## Question

Milestones 452-456 made the showcase's strand hair look more like its cards on lavapipe: the cards' texture filled
under its transparent texels, the guides' own colours, the strands lit as fibres (decision 0614). What lavapipe cannot
say: what the fibres cost on a GPU, and how the strands look there against the cards. Strand hair by default for the
people seen close was the M445 assessment's way to AAA characters, once it is better than the cards and its cost known.

## Measured

`strands_bench.gd --what=hair --hair_modes=ribbons,strands,fibres` (four heads of 10 000 strands 1.2 m away and as a
group at 4 m; TAA; the release template; three processes of two alternating rounds; medians of six):

| | GPU, close | GPU, group | frame, close | frame, group |
|---|---:|---:|---:|---:|
| the ribbons | 2.107 ms | 1.966 ms | 2.335 ms | 2.181 ms |
| the strands, Kajiya-Kay | 3.073 ms | 2.220 ms | 3.393 ms | 2.454 ms |
| the strands, fibres (decision 0614) | 3.187 ms | 2.253 ms | 3.497 ms | 2.482 ms |

The passes' timestamps (`--passes=1`): the strand passes 2.45 ms close for Kajiya-Kay, 2.57 ms for the fibres; the
difference is in the points pass, where each point is lit (0.19 → 0.25 ms close, 0.12 → 0.15 ms as a group). The
fibres cost 0.11 ms of the GPU close up and 0.03 ms as a group, 4 % and 1.5 % of the strands. The strands against the
ribbons: +0.97 ms close, +0.25 ms as a group (milestone 330 had 3.08 against 2.34 ms of frame close up).

`person_look.gd` on the RTX (the editor build, 1280 × 720, the showcase's sun and lamp), Giulia, Rosa and Marco from
behind and from the front, their cards and their rasterized strands (`--strands=2`, lit as fibres with the cards'
colours: the showcase's settings). Figure `docs/showcase/hair_strands_rtx_m460.jpg`:

* Giulia's and Marco's strands look like their cards, the strands' outline softer.
* Rosa's white bob is greyer with strands, its side away from the sun darker: over the pixels where the two pictures
  differ, the strands give 0.16 of linear light against the cards' 0.28 from behind, 0.33 against 0.44 from the front.
  Giulia 0.09 against 0.11, Marco 0.08 against 0.14 from behind (those pixels include the outlines' changes).

## Decision

The fibres stay the showcase's lighting for strands: a few per cent of the strands' cost, and the cards' look. The
strands stay off for the people: on the RTX they look as the cards do, not better, darker on Rosa's white hair, for
about 1 ms of GPU for four heads close up. Better hair will come from a real groom (milestone 330: the guides are
traced from the cards, a shell over them), not from the renderer.

## Next

* Why the strands are darker than the cards where the light is low: the cards under the strands are darkened
  (`FellowPerson`), and the strands' deep opacity shades their inner layers; measured on one head, apart.

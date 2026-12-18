# FellowEngine — milestone 460 report (the strands on the RTX)

Status: **FINAL** (2026-12-18). Branch `fellow/geometry`. Decision 0618 (a measurement). The RTX 5070 Ti laptop (job
m460a, the owner: "możesz użyć GPU"); the cloud container.

## What

Milestones 452-456 brought the showcase's strand hair closer to its cards on lavapipe; the last of them lit the strands
as fibres, as the cards are lit. Two things only a GPU could answer: what the fibres cost, and whether the strands look
better than the cards on a real GPU, where they could become the people's hair close up.

The laptop's job queue had stopped since 15 December; it was started again from the file manager (with the owner's
permission) and job m460a built milestone 459 with a bench option, `strands_bench.gd --hair_modes`.

## Measurements

Four heads of 10 000 strands at 1080p, the release template (medians of six alternating runs):

| | GPU close up | GPU as a group |
|---|---:|---:|
| the ribbons | 2.11 ms | 1.97 ms |
| the strands, lit as before (Kajiya-Kay) | 3.07 ms | 2.22 ms |
| the strands, lit as fibres | 3.19 ms | 2.25 ms |

The fibres cost 0.11 ms close up and 0.03 ms as a group, in the pass that lights each strand point.

The showcase's Giulia, Rosa and Marco close up on the RTX, with their cards and with strands
(`docs/showcase/hair_strands_rtx_m460.jpg`): Giulia and Marco look the same either way, the strands' outline softer.
Rosa's white bob is greyer with strands, darker on its shaded side.

## Decision

The fibres stay the strands' lighting. The strands stay off for the people: on the RTX they are no better than the
cards, for about 1 ms of GPU for four heads close up. Better hair needs a real groom, not a better renderer.

No engine code changed (a bench option only), so the regression suite was not run.

## Next

* Why the strands are darker than the cards in low light: the cards under them are darkened to 75 %, and the strands'
  own deep opacity shades their inner layers.

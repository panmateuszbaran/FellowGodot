# FellowEngine — milestone 312 report (the local virtual maps' cost on the GPU)

Status: **FINAL** (2026-12-04). Branch `fellow/geometry`. Decision 0463. On the RTX 5070 Ti laptop (jobs m306b, m312b-m312h)
and in the cloud (lavapipe).

Job m306b timed milestones 303-311 in the osteria on the RTX: through the local virtual maps (decisions 0459-0462) the
frame was 47.4 ms against 8.65 ms through the shadow atlas. This milestone found where the time went and took most of it
out.

* **Static layers** (as the sun's map, decision 0396): each page of the local maps has a static layer in a second pool,
  drawn only when its static casters change; a page under a dynamic caster — the room's fourteen people under the
  chandelier — is made again from it every frame, the dynamic casters alone drawn over the copy. 2544 draws a frame →
  666; the fire's light, which follows its flames and started its maps over every frame for nothing, keeps the atlas.
  The osteria: 47.4 → 38.5-40.6 ms. Not enough.
* **Where the rest went**: the passes' timestamps put 29 ms in the opaque pass (32.0 against 3.2 ms), 0.8 ms in the maps'
  own passes. Smaller regions for the dynamic passes (16, 4, 2, 1 pages): the same time. With the chandelier a point
  (the hard lookup alone): still 23 ms. The lookup compiled but never run (experiment 23): still slow; its loops kept
  rolled (24): no faster. Without the colour passes' requests for the soft filter's pages (decision 0461's atomics):
  12.7 ms. An atomic in a fragment shader is a side effect, and with it the GPU gives up the early depth test: the
  opaque pass shaded every hidden fragment of every pipeline that had the lookup compiled in.
* **No atomics in the colour passes**: the marking pass asks for the filter's pages (within 8 texels and 2 of the
  receiver on the mips between the pixel's and the blocker search's — the filter's radius is under 8 texels of the mip
  it takes). Lavapipe: the same pixels, 7-15 % more pages resident. The osteria through the maps **11.1-12.4 ms** against
  8.7-9.5 through the atlas; with the chandelier a point 8.8-9.5 against 7.8-8.8.
* Also: the filter's bilinear footprints gathered (one table lookup for four texels: the lab's sized lights 2.2-2.4 →
  1.6-1.7 ms at 1080p, the same pictures), tables uploaded by the range that changed, a light moving every frame left to
  the atlas (lavapipe: its update 218 → 2 µs).

## Checks

* Lavapipe: the lab (`benchmarks/tools/spot_vsm/`, new `--orbit`, `--movelight`, `--region`, `--perf`) against
  milestone 311's build: still scenes the same pixels; a ball circling through the light 61-143 draws a frame → 1, a few
  pixels a texel off where a pass's rectangle differs.
* The image regression suite with the release template: 60 of 60 after the static layers; after the atomics went the
  `vsm_local` group and four base scenes, then the whole suite again with milestone 313.
* RTX: jobs m312c (static layers), m312d (dynamic regions, the passes' times), m312e (the chandelier a point), m312f
  (experiments 23 and 24), m312g (the requests left out), m312h (the result, the lab, frames inside).

## Next

1. The sized lights' lookup: 2.2 ms more than the atlas's PCSS in the osteria's opaque pass (16 search and 16 filter
   taps a pixel) — the blocker search shared by pixel quads, as the sun's (decision 0400).
2. Contact shadows for omni and spot lights (milestone 313).
3. The atlas left undrawn for lights the maps serve.

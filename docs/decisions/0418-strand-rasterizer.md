# 0418 — Hair strands drawn by a compute rasterizer, their coverage added up

Status: **KEEP as an option** (`FellowHair3D.render_mode`, ribbons by default) · Branch `fellow/geometry` · Node:
`FellowHair3D.render_mode` (`RENDER_MODE_RIBBONS`, `RENDER_MODE_STRANDS`) · Code:
`servers/rendering/renderer_rd/effects/fellow_strands.{h,cpp}`, `shaders/effects/fellow_strands.glsl`,
`forward_clustered/render_forward_clustered.cpp` (`_fellow_render_strands`, before the gas volumes and the transparent
pass), `modules/fellow_fluid/fellow_hair_3d.{h,cpp}` · Check: `bench/hair_check.gd --render_mode=strands` on lavapipe,
the regression scene `hair_strands` · GPU time: not measured yet (this milestone ran on the cloud's CPU Vulkan driver
alone)

## Problem

`FellowHair3D` (decision 0248) draws each strand as a ribbon facing the camera, at least a pixel wide; a thinner
strand's coverage (0.4 mm at the root: a third of a pixel at a metre in a 75° view at 540 lines) goes to its alpha,
dithered, for TAA or FSR to resolve over frames. Sparse dithered strands do not resolve: the hair is noisy, the
background and the scalp show through in single pixels, and without TAA it is a scatter of dots (`hair_check.gd`'s
pictures: `hair_back`, the left of the figures below). The question asked was whether FellowEngine has a strand
renderer for hair or grass; it had none.

## Change

`render_mode` `RENDER_MODE_STRANDS`: the strands are drawn by `FellowStrands`, a compute rasterizer, in four passes over
the hair's screen rectangle (its boxes projected: the guides' points this frame, grown by 2 cm):

1. **clear** the rectangle's accumulation (8 words a pixel: the nearest strand's view depth, the optical depth, the
   light's weight, its three channels, the motion vector's two);
2. **depth**: one thread a segment (`strands × segments`), each segment a line of the strand's true width (root to tip,
   `width_scale` as the ribbons' level of detail), walked along its major axis a column at a time; at each pixel it
   covers in front of the depth buffer, the nearest strand's view depth (`atomicMin`);
3. **accumulate**: each segment lit at both ends — the ribbons' material (Kajiya-Kay's diffuse, the two shifted
   lobes, light through it from behind, the root's and the layers' occlusion, the colour's variation), every
   directional light of the scene shader's buffer with its shadow map (or the virtual shadow map's pages), the hair's
   deep opacity (`self_shadow`, decision 0268), the environment's ambient light and sky — the light interpolated along
   it; at each pixel its coverage (width × length in the pixel, box-filtered across at least 1.2 pixels, the tips
   fading as the ribbons' alpha) added as optical depth (−log(1 − c), integer atomics), its light weighted by the
   coverage and by exp(−(depth − nearest) / 2 cm) (the front strands' light dominates, as compositing front to back
   would give), and its motion vector (the guides' last half against this one, as the ribbons' instance data has it)
   weighted the same;
4. **composite**: the strands' average light over the colour buffer by 1 − exp(−optical depth); and the motion
   vector of the pixel of the 3 × 3 about each pixel they cover most, where they cover 30 % of it or more (TAA
   reprojects with the motion of the nearest depth in a 3 × 3, and the strands are not in the depth buffer: the pixels
   about them carry their motion too).

The ribbons stay, casting the shadows only (the node's `cast_shadow`, made shadows-only; off: not drawn at all). Integer
atomics make the result independent of the order the GPU runs the segments in: exact on lavapipe from run to run. The
segments a strand is drawn with follow the hair's size on the screen (one every 8 pixels, at least 4, at most the
ribbons' 24). The accumulation covers the rectangle only (32 bytes a pixel: a head close up 600 × 600 pixels, 11.5 MB).

Without Forward+ (`gl_compatibility`, `mobile`), with the viewport's 3D MSAA or in XR the ribbons are drawn, with a
configuration warning; reflection probes do not see the strands (nor the shadows-only ribbons).

## Checks (lavapipe, 960 × 540, `hair_check.gd`)

The check's head (10 000 strands of 160 guides, the sun from behind its right with shadows, a fill light, TAA): its
checks pass with the strands drawn (`strands_drawn`); pictures against the ribbons (the left of each pair):

* **back**: the ribbons' dithered dots and holes become strands with their coverage; the hair's mean level within
  10 of the ribbons' (97 / 89 / 87 against 88 / 79 / 75), darker strands between lighter ones instead of single-pixel
  speckle;
* **side**: the highlights continuous along the strands, the mean 20 levels lighter (the ribbons' dither holes show the
  hair's shadowed inside: the strands composite their nearest layers);
* **front**: within 2-6 levels on average;
* **turning** (the head mid-turn, the strands moving): sharp strands with the motion vectors written (TAA follows them;
  without them the first version smeared the moving hair). `hair_lod_check.gd`'s egg-shaped head settling (frame 40,
  the hair falling): with the motion written only where the strands covered half a pixel the thin tips trailed (TAA
  took the background's motion from a neighbour); with the 3 × 3's they are sharper.

Figure: `docs/showcase/hair_strands_m278.jpg` (rows: the ribbons with TAA, the strands with TAA, the strands without).

The time of the whole frame on lavapipe (Mesa's CPU Vulkan driver: relative only — it rasterizes on the CPU, so the
ribbons' many thin quads cost it more than a GPU), `hair_lod_check.gd`, 10 000 strands, the median of 15 frames:

| camera | ribbons | strands |
|---|---|---|
| 1 m | 779 ms | 658 ms |
| 4 m | 778 ms | 551 ms |
| 8 m (level of detail: 2 398 strands) | 301 ms | 226 ms |
| 8 m, all 10 000 strands | 753 ms | 540 ms |
| 16 m, all 10 000 strands (4 segments a strand) | 708 ms | 437 ms |
| 60 m (500 strands) | 131 ms | 107 ms |

The first version took the light from "the first directional light" (`FellowRTLighting`, as the gas volumes do): in the
check that was the fill light, and the hair was a third darker than the ribbons; the scene shader's directional lights
are now all taken from its own buffer. Its shadow map was read 1 cm towards the light (as the gas reads it): the hair's
inside got the whole sun and looked grey; now 3 mm, with a sharper falloff (1/e at 6.7 mm behind the nearest caster).
Lit once per segment (its middle), a highlight moved along a strand in 1.3 cm steps; now both ends, interpolated.

The regression suite (lavapipe): 49 of 49 exact — every scene of before against its golden (the default is the
ribbons: `FellowStrands` does nothing without a strand set), and the new scene `hair_strands` (`hair` with
`render_mode` strands; blessed, then exact against it in the suite's run).

## Limits

* Omni and spot lights do not light the strands yet (the ribbons' material is lit by them): hair under a lamp at night
  is lit by the ambient light and the directional lights only. (Milestone 279, decision 0419: they do.)
* The strands are drawn after the opaque surfaces and before the gas volumes and the transparent pass, and write no
  depth: smoke or a transparent surface behind the hair is drawn over it as if in front.
* GPU time not measured (no GPU this milestone): 240 000 segments a frame for the check's head close up, all with
  integer atomics; the ribbons stay the default until the RTX has measured both (`bench/strands_bench.gd`, milestone
  282: ribbons against strands, meshes against grass blades, alternating in one process).

## Decision

KEEP as an option: `render_mode` STRANDS draws thin, dense hair without the dither's noise and with its own motion, from
the same guides, look and level of detail; the ribbons remain the default (stock behaviour unchanged, the regression
suite exact) until the strands' GPU cost is known.

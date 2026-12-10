# FellowEngine — milestone 393 report (the rain's ripples on Compatibility)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0550. The cloud container; no GPU.

## What

Milestone 391 brought wet streets and puddles to the Compatibility renderer, but they lay still in the rain. On Forward+
and Mobile a compute kernel draws rings spreading from drops into a tiling texture. Compatibility has no compute, so
the kernel is now a full-screen pass:
* **The texture.** A 256 x 256 half-float texture holds the water's slopes, height and the puddles' noise; its mip
  levels come from `glGenerateMipmap`.
* **The drops.** Each of the 75 cells' drop this frame is worked out on the CPU, by the kernel's own expressions, and
  handed to the pass. Each texel then tests 27 cells, as the kernel does.
* **When it runs.** Once per step of the rain's clock, and once more when the rain stops, so the water stills.
* **Reading it.** Wet materials read the texture on milestone 390's units, above the stage's own.

It needs float colour targets (`EXT_color_buffer_float` on WebGL 2 and OpenGL ES); without them the puddles lie still,
as before. The rain node's warning on Compatibility now names only the snow's tracks, and only when tracks are on.

## Checks

| a puddle close up in full rain (`ripples`, new) | |
|---|---:|
| pixels the ripples change, Forward+ | 1 738 |
| of those, changed on Compatibility too | **1 598** (92 %) |
| correlation of the two ripple effects | **0.894** |

* The rings fall in the same places with the same sizes. The drops come from the same hashes at the same clock.
* The wide `rain` scene moved by at most 3 levels: at that distance the rings are smaller than a pixel.
* With 16 texture units both scenes are drawn as with the driver's units.
* The whole suite: 119 scenes (`base/ripples`, `compatibility/ripples` and `compatibility_units/ripples` new; `rain`
  blessed again in both Compatibility groups), 118 identical, `base/gi_cover` 1 level off in 0.08 % of its pixels,
  within its known tolerance; the eleven scenes of `compatibility_units` equal to `compatibility`'s; 28 minutes.

## Next

* The snow's tracks on Compatibility (their kernel as a pass, as the trampling's in milestone 368).

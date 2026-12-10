# FellowEngine — milestone 395 report (Compatibility's first light summed in linear light)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0552. The cloud container; no GPU.

## What

The Compatibility renderer drew FellowEngine's scenes brighter than Forward+: a quarter brighter in the kit's games,
and in the weather scenes of the last milestones the snow saturated to white. It had been taken for stock's difference.

Tests found the cause:
* **Simple scenes match.** A plane under a straight or slanted sun, a colour ambient or the sky, with linear or filmic
  tone mapping, draws the same pixel values on both renderers.
* **One switch parts them.** Turning on the sun's shadows with the sky's ambient light does.

Stock's Compatibility shader draws the first shadowed light in the same pass as the base (ambient light, the sky,
unshadowed lights). It tone maps and encodes each part to sRGB separately, then adds them. Since sRGB(a) + sRGB(b) is
more than sRGB(a + b), a sunlit scene with shadows and a sky comes out too bright.

`rendering/fellow/lights/compatibility_linear_sum` (off, start-up) sums the two in linear light and tone maps once, as
Forward+ does.

## Checks

| Compatibility against Forward+, levels mean | stock | option on |
|---|---:|---:|
| `snow_tracks` (one shadowed sun) | 39.586 | **0.155** |
| `meadow` | 15.470 | **4.570** |
| `snow_patches` | 31.939 | **10.428** |
| `rain` | 41.021 | **15.615** |
| `materials` | 48.839 | **21.134** |
| `spot_shadows` | 13.245 | **5.048** |
| `terrain` | 16.214 | 25.549 |

* What remains in the others is what Compatibility does not draw: volumetric fog, IES profiles, the rainbow, and
  several shadowed lights (each later light still blends in sRGB).
* **`terrain` got worse**, from another error that the bright sum had half hidden. The terrain's shader works its albedo
  out in linear light, but Compatibility reads a material's ALBEDO as sRGB and converts it again, so the terrain draws
  dark there.
* New suite group `compatibility_linear`. Off, the frame is stock's: the `compatibility` goldens are unchanged.
* The whole suite: 128 scenes (the six of `compatibility_linear` new), 126 identical, `gi_cover` 1 level off in 0.08 %
  of its pixels in `base` and 0.10 % in `sdfgi_gather`, within its known tolerance; Forward+, Mobile and the stock
  Compatibility groups unchanged; 30 minutes.

## Next

* FellowTerrain3D's albedo on Compatibility (sRGB where that renderer expects it).

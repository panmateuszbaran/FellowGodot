# FellowEngine — milestone 427 report (a sky's debanding noise in linear light on Compatibility)

Status: **FINAL** (2026-12-14). Branch `fellow/geometry`. Decision 0585. The cloud container; no GPU.

## What

ProceduralSkyMaterial and PhysicalSkyMaterial add a debanding noise of ±1/255 by default. Forward+ adds it to the sky's
linear light, before its tone mapper exposes, tone maps and encodes the picture. Under a dark sky that amplifies it:
`sky_gradient`'s ground half varies by ±4 levels from pixel to pixel. The Compatibility renderer added the same noise
after its sky shader had encoded the colour, at about a level. Every scene with such a sky (forty of the suite's)
carried the difference.

**The change (decision 0585).** `rendering/fellow/shading/compatibility_sky_debanding` (off, start-up). The sky shader
adds the noise before the exposure, in every pass it draws (the radiance cubemap's too), as Forward+ does. It is the same
function at the same pixels. This renderer draws flipped in y, so its pixel coordinates count from the picture's top as
Forward+'s do, and `sky_gradient`'s rows now read Forward+'s values.

## Measurements

Every Compatibility option, against Forward+'s goldens:

| scene | without | **with** |
|---|---:|---:|
| `sky_gradient` | 1.10 | **0.21** |
| `face` | 1.28 | **0.45** |
| `hair` | 1.18 | **0.66** |
| `interiors` | 0.91 | **0.43** |
| average without the 4 GI scenes | 0.84 | **0.74** |

36 of the 59 base scenes come closer and none goes further. 40 are within 1 level of Forward+ (37 before).

**Cost:** none to speak of: the same noise in another place.

**The suite:** 269 of 270 scenes (6 new: the `compatibility_sky_debanding` group) identical to their goldens and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged; the release
template's pictures identical to the editor build's; no errors; 81 minutes.

## Where Compatibility stands

With every option, the base scenes' average distance from Forward+, the GI scenes aside, went from 1.17 levels before
milestone 423 to 0.74 after this one. The largest gaps left:
* GI (17-37 levels): SDFGI is Forward+'s only.
* `blades` (3.5): grass blades drawn by Forward+'s strand rasterizer, boxes here.
* `spot_shadows` (3.1): the shadow maps' texels.
* `weathering` (2.3): its facade's streaks.
* `fire` (1.9): FellowGasVolume3D is drawn on Forward+ and Mobile only.

## Next

* **Grass blades on Compatibility**, drawn as geometry within the strand range.
* `screen_light` (2.0): an area light's textured light is bluer on Forward+.

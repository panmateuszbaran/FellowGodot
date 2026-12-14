# FellowEngine — milestone 422 report (soft shadows from a light's size on Compatibility)

Status: **FINAL** (2026-12-14). Branch `fellow/geometry`. Decision 0580. The cloud container; no GPU.

## What

Forward+ and Mobile give an omni or spot light with a size soft shadows (PCSS): sharp where a caster touches the
receiver, soft further away. The Compatibility renderer ignored the size. It filtered a spot light's shadow with a
fixed kernel and an omni light's not at all. The suite's `soft_lights` was 2.17 levels from Forward+ with every
Compatibility option, its shadows hard-edged.

**The change (decision 0580).** `rendering/fellow/shadows/compatibility_soft_shadows` (off, start-up). In its own pass,
a spot or omni light with a size and a blur samples its shadow as the other renderers do:
* a blocker search over a Vogel disk of the positional soft shadow quality's sample count, rotated per pixel;
* the map read as depths through a sampler object without the comparison, on a FellowEngine texture unit;
* the penumbra from the blockers' depth, then a filter over a disk that wide;
* Forward+'s receiver plane, so that a surface the light sees at a slant does not shadow itself.

A spot light's disk lies in its map's coordinates, an omni light's in metres round the direction to the pixel in its
cube map.

## Measurements

| `soft_lights`, every other option | stock's shadows | **soft** |
|---|---:|---:|
| levels from Forward+ | 2.17 | **1.41** |
| pixels more than 16 levels off | 3 870 | **1 047** |

Most of the rest is the per-pixel rotation's noise, which differs between the renderers, and the sun's shadow: its
angular distance is not part of this milestone. Scenes whose lights have no size draw the same pictures. With 16
texture units, as in a web browser, the scene draws the same, without errors.

**Cost:** not measured, no GPU. Up to twice the sample count's taps (16 at Soft Low) in a soft light's pass.

**The suite:** 235 of 236 scenes (3 new: the `compatibility_soft_shadows` group) identical to their goldens and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation; the release template's 1 level off in 2.4 %);
every other picture unchanged; the release template's other pictures identical to the editor build's; no errors; 80
minutes.

## Next

* **Directional lights' angular distance** on Compatibility: the same search per cascade.
* **GI on Compatibility**, the widest gap left (17-37 levels).

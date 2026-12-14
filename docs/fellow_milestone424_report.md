# FellowEngine — milestone 424 report (a background colour as on the other renderers, on Compatibility)

Status: **FINAL** (2026-12-14). Branch `fellow/geometry`. Decision 0582. The cloud container; no GPU.

## What

Forward+ and Mobile draw an environment's background colour (Clear Color, Custom Color) like the rest of the scene:
linearized, exposed and tone mapped. The Compatibility renderer cleared the screen with the colour as it is, which
went wrong in three places:
* **Tone mapping.** A tone mapper did not touch the background. `lightning`'s ACES sky stayed 5 levels where Forward+'s
  is black.
* **Glow.** With glow, the cleared value was read as linear light and encoded again: a dark blue sky turned white.
* **Reflection probes.** A linear reflection probe (decision 0563) took the sRGB value as linear light, so `lights`'
  chrome ball and floor reflected grey.

**The change (decision 0582).** `rendering/fellow/shading/compatibility_background_color` (off, start-up). A background
colour is drawn by the sky pass with the default clear-colour shader, the path stock took only with fog:
* tone mapped with the scene, or left linear where the scene is post-processed and in linear probes;
* drawn over the environment's sky when it has one, as Forward+ draws it;
* its energy applied once without fog.

## Measurements

The 58 base scenes, every Compatibility option, against Forward+'s goldens:

| scene | without | **with** |
|---|---:|---:|
| `lightning` (ACES) | 2.45 | **0.20** |
| `lights` (a reflection probe) | 1.84 | **0.11** |
| `meadow` (filmic) | 1.39 | **0.15** |
| `sun_function` | 0.75 | **0.11** |
| `light_function`, `shadowed_street`, `ies_lights`, `many_lights` | 0.16-1.12 | +0.06 to +0.46 |
| average (without GI) | 2.55 (1.00) | **2.47 (0.91)** |

The new scene `background_color` (glow, ACES, energy 1.5, a sky for the reflections) is 53 levels from Forward+ on
stock Compatibility and 0.49 with the option. On `lightning`, the option takes these variants to within 0.08-0.72
levels:
* glow (3.66 before);
* Clear Color (1.95);
* filmic (0.56);
* AgX (1.60);
* an energy of 2 (4.07).

**The four scenes that go further** have near-black backgrounds. The sky pass encodes them with the shaders'
approximate sRGB curve, which turns colours darker than about 3 levels of 255 black. Stock's clear wrote them exactly.
The same curve darkens every near-black surface on Compatibility, and it is the next target.

**Cost:** not measured, no GPU. One draw of the background's pixels where stock cleared.

**The suite:** 249 of 250 scenes (7 new: the `compatibility_background_color` group and `background_color` in the base
group) identical to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every
other picture unchanged; the release template's pictures identical to the editor build's; no errors; 85 minutes.

## Next

* **An exact sRGB encoding and decoding on Compatibility.** Its shaders' approximations crush near-blacks: a polynomial
  decode four times too dark at 0.01, and an encode without the linear segment.
* **GI on Compatibility**, the widest gap left (17-37 levels).

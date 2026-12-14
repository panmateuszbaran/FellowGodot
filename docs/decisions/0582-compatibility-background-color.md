# 0582 — a background colour drawn as on the other renderers, on the Compatibility renderer

Status: **KEEP** (`shading/compatibility_background_color`, off, start-up) · Branch `fellow/geometry` · Code:
* `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`: the background drawn by the sky pass, its material and energy;
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `compatibility_background_color` group.

## Problem

An environment whose background is a colour (`BG_CLEAR_COLOR`, `BG_COLOR`) is drawn by Forward+ and Mobile like the
rest of the scene (`render_forward_clustered.cpp`):
* the colour is linearized and multiplied by the background energy;
* it is written into the HDR buffer, then exposed, tone mapped and encoded with the scene.

The Compatibility renderer clears the screen with the colour as it is, without fog. That has three consequences:
* **Tone mapping.** The background skips the tone mapping and the exposure. With ACES, the suite's `lightning` has a
  sky of 5 levels where Forward+'s is black, 2.45 levels from Forward+ with every Compatibility option.
* **Post-processing.** When the scene is post-processed (glow), the cleared value lands in the linear buffer as if it
  were linear light, and is encoded again. A dark blue background (0.18, 0.24, 0.36) turned white.
* **Reflection probes.** A probe with `compatibility_linear_probes` (decision 0563) holds linear light, and stock
  cleared its faces with the sRGB value. The chrome ball and the floor of `lights` reflected a grey background that
  Forward+ reflects as near-black: 1.84 levels from Forward+.

Compatibility already drew the colour through the sky pass when there was fog. With fog it picked the environment's
sky over the colour when the environment had one. Forward+ always draws the colour.

## Change

`rendering/fellow/shading/compatibility_background_color` (off, read at start-up). A background colour is drawn by the
sky pass with the default clear-colour shader, as the fog path already did:
* tone mapped and encoded with the scene when the scene is tone mapped in its draws;
* left in linear light when the scene is post-processed, and in a linear reflection probe;
* drawn over the environment's sky when the environment has one, as on Forward+.

Without fog, the background energy is applied once, to the colour. Forward+ clears with the colour times its energy.
Stock's fog path also multiplies the sky pass by the energy, and so does Forward+'s, so it keeps that with fog.

The pass covers the background's pixels only (the sky's depth test). It costs one full-screen draw where stock cleared.

New scene `background_color`: a Custom Color of energy 1.5, ACES, glow, a procedural sky for the reflections, a chrome
ball and an emissive one. Stock Compatibility draws it 53 levels from Forward+; with the option, 0.49.

## Measurements

The 58 base scenes, every Compatibility option (decision 0581's included), against Forward+'s goldens (lavapipe):

| scene | without | **with** |
|---|---:|---:|
| `lightning` (ACES) | 2.45 | **0.20** |
| `lights` (a reflection probe) | 1.84 | **0.11** |
| `meadow` (filmic) | 1.39 | **0.15** |
| `sun_function` | 0.75 | **0.11** |
| `light_function` | 1.12 | 1.58 |
| `shadowed_street` | 0.81 | 1.06 |
| `ies_lights` | 0.34 | 0.57 |
| `many_lights` | 0.16 | 0.22 |
| average | 2.55 | **2.47** |
| average without the 4 GI scenes | 1.00 | **0.91** |

* 4 scenes come closer and 4 go further; 34 are within 1 level (32 before). No errors.
* `lightning` as variants, without the option → with it:

  | variant | without | with |
  |---|---:|---:|
  | glow | 3.66 | 0.29 |
  | Clear Color | 1.95 | 0.08 |
  | a sky for the reflections | 2.46 | 0.21 |
  | filmic | 0.56 | 0.31 |
  | AgX | 1.60 | 0.72 |
  | energy 2 | 4.07 | 0.45 |

  The energy variant gave 2.20 with the energy applied twice, as with fog.

**Why four scenes go further.** Their backgrounds are near-black, (0.01, 0.012, 0.02) and the like, with linear tone
mapping. Stock's clear writes them exactly. The sky pass passes them through the shaders' sRGB encoding
(`tonemap_inc.glsl`), an approximation, `1.055 x^(1/2.4) - 0.055` without the linear segment:
* it turns linear values below 0.0008 (about 3 levels of 255) to black;
* it darkens those up to about 10 levels.

Forward+ encodes exactly. The same approximation darkens every near-black surface of Compatibility's scenes, and the
next milestone is to replace it.

No GPU here, so the cost is counted, not measured: one draw of the background's pixels with the default sky shader.

The suite: 249 of 250 scenes (7 new: the `compatibility_background_color` group and `background_color` in the base
group) identical to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every
other picture unchanged; the release template's pictures identical to the editor build's; no errors; 85 minutes.

## Decision

KEEP, off as the other Compatibility options.

# 0553 — the terrain's albedo on the Compatibility renderer

Status: **KEEP** · Branch `fellow/geometry` · Code: `modules/fellow_world/fellow_terrain_3d.cpp` (the shader's
`albedo_texel()` and `albedo_out()`) · Check: the regression suite (`base/terrain_albedo` and
`compatibility/terrain_albedo` new; the terrain scenes' Compatibility goldens blessed again; `terrain` and `impostors`
added to `compatibility_linear`)

## Problem

Decision 0552 found FellowTerrain3D darker on Compatibility than on Forward+. That renderer differs from the others in
how a material's colours reach its lighting:
* **No conversion before the material's code.** Colour uniforms with `source_color` are not converted to linear light,
  and textures with it are not decoded.
* **ALBEDO is taken as sRGB.** The scene shader converts ALBEDO from sRGB to linear after the material's code.

StandardMaterial3D passes its colour and texture straight through, so it draws alike everywhere. A shader that works
its albedo out in linear light draws darker. A code shader's `ALBEDO = vec3(0.2)` draws 124 on Forward+ and 50 on
Compatibility.

The terrain's shader is one of these. Its layers' colours come as linear vectors, its texels are blended, height-mixed
and varied in linear light, and the sum is written to ALBEDO. On Compatibility the texels came in undecoded and the sum
was converted again.

## Change

In the terrain's shader, under `#if CURRENT_RENDERER == RENDERER_COMPATIBILITY`:
* **The texels.** The layers' albedo texels are decoded from sRGB (`albedo_texel()`) where they are read.
* **The sum.** It is encoded to sRGB (`albedo_out()`) before it is written to ALBEDO, so that the scene shader's
  conversion gives the linear sum back.

Forward+ and Mobile compile the functions as identities: their frames are unchanged. The virtual texture's path is
RenderingDevice-only and is left as it is.

## Measurements

`terrain_albedo` (new): a flat terrain with one textured layer beside a StandardMaterial3D plane of the same colour and
texture, lit by a sun without shadows and a colour ambient, so that decision 0552's sum does not enter. The terrain's
mean colour on Compatibility (llvmpipe), against Forward+'s (lavapipe):

| | terrain | plane |
|---|---|---|
| Forward+ | 88.7, 80.1, 78.5 | 99.6, 82.8, 66.6 |
| Compatibility, before | 66.2, 59.7, 61.7 | 99.5, 83.0, 67.0 |
| Compatibility, after | **88.3, 79.8, 77.6** | 99.5, 83.0, 67.0 |

The whole picture is 1.277 levels mean from Forward+'s, with no pixel more than 16 off.

The suite's terrain scenes have a shadowed sun, so decision 0552's sum enters. Against Forward+'s goldens, levels mean:

| scene | stock | this change | with `lights/compatibility_linear_sum` |
|---|---:|---:|---:|
| `terrain` | 16.214 | 25.838 | **5.058** |
| `terrain_holes` | 15.889 | 25.262 | **5.025** |
| `impostors` | 27.179 | 38.514 | **5.527** |

* **Without decision 0552's option** the terrain now draws as bright as the scene's other materials. All are too bright
  by stock's sRGB sum, which makes these scenes further from Forward+. Before, the terrain's own darkness had partly
  offset that error.
* **With the option** the terrain scenes come within about 5 levels of Forward+.
* **16 texture units** draw all four terrain scenes as with the driver's units.
* **The whole suite:** 133 scenes (`base/terrain_albedo`, `compatibility/terrain_albedo`,
  `compatibility_units/terrain_albedo` and two in `compatibility_linear` new; the terrain scenes' Compatibility goldens
  blessed again), 132 identical, `base/gi_cover` 1 level off in 0.08 % of its pixels, within its known tolerance;
  Forward+'s and Mobile's terrain scenes unchanged; 29 minutes.

## Decision

KEEP. The terrain's colours are now right relative to the scene's other materials on Compatibility, as on the other
renderers. The pictures with the stock sum move away from Forward+'s because the rest of the frame is the error there,
and decision 0552's option corrects that rest.

Found, not changed here: FellowEngine's other code shaders that work out their albedo in linear light have the same
fault on Compatibility. These are the water (`scattering`, foam), the burning objects' ash and char, the hair, the
interiors' dirt and the shallow water's foam, each to be checked against its scene.

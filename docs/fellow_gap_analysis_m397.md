# FellowEngine — where it stands after milestone 397

Status: assessment, 2026-12-10 (a follow-up to `fellow_gap_analysis_m385.md`). Milestones 386-397 ran in the cloud, on
lavapipe and llvmpipe, without a GPU by the owner's decision. Their subject is the renderers other than Forward+:
Mobile's last gaps and, above all, Compatibility, the renderer of the web and of older phones.

## 1. The milestones

| milestone | decision | what changed | checked |
|---|---|---|---|
| 386 | 0543 KEEP | MultiMesh instance ranges on Compatibility: impostors and the HLOD's instancing on the web | foliage to impostors 6.90 → 0.65 levels from Forward+ |
| 387 | 0544 KEEP | `proto_beacons`, the kit's weather and fire as play | its play steps pass on the three renderers |
| 388 | 0545 KEEP (off) | volumetric fog on Mobile (`post/volumetric_fog/mobile`) | `sun_shafts` 25.20 → 1.12 levels |
| 389 | 0546 KEEP | positional lights in Mobile's fog | `ies_fog` 7.61 → 0.81 levels |
| 390 | 0547 KEEP | FellowEngine's GL samplers above a stage's units; `debug/gl_texture_units` emulates a 16-unit device | wind plants with five textures at 16 units 3.81 → 0 levels |
| 391 | 0548 KEEP | the weather on surfaces on Compatibility (wet, puddles, frost, snow, shelter) | the rain's effect against Forward+'s 25.74 → 8.97 levels apart |
| 392 | 0549 KEEP | the terrain's layer textures fit 16 units | `terrain` at 16 units 11.00 → 0 levels |
| 393 | 0550 KEEP | the rain's ripples on Compatibility (the kernel as a pass) | the rings' effects correlated at 0.894 |
| 394 | 0551 KEEP | the snow's tracks on Compatibility | the tracks' effects correlated at 0.998 |
| 395 | 0552 KEEP (off) | Compatibility's first shadowed light summed in linear light (`lights/compatibility_linear_sum`) | `snow_tracks` 39.59 → 0.16 levels, `meadow` 15.47 → 4.57 |
| 396 | 0553 KEEP | the terrain's albedo in the colour space Compatibility takes | a terrain beside its colour's plane: 22 → 1 level |
| 397 | 0554 KEEP | a shared colour snippet; the interiors' rooms on Compatibility | `interiors` 13.10 → 4.52 levels (with 0552) |

Rejected on the way: the snippet in the lightning's and the rain drops' shaders (no gain where measured: blended
materials on Compatibility blend in sRGB).

## 2. Compatibility, scene by scene

SURVEY

## 3. The scores again (judgment, as in m307-m385)

SCORES

## 4. Learned on the way

* **An emulator for a limit finds bugs a desktop hides.** Limiting llvmpipe to WebGL's 16 texture units
  (`debug/gl_texture_units`) found the wind reading a material's AO texture (milestone 390). It also found the terrain
  needing 22 samplers (milestone 392). Neither showed on a 32-unit desktop, and neither raised an error.
* **"The renderers differ" is a hypothesis, not an explanation.** Compatibility's brightness had been put down to
  stock's renderers since m368. Six small scenes isolated it in an hour: plain light matched, and shadows with a sky did
  not. Stock adds two separately encoded sRGB colours (milestone 395).
* **A fix can make a picture worse against the reference.** Correcting the terrain's albedo moved it further from
  Forward+ until milestone 395's sum was on: the error it had half hidden was in the rest of the frame. The measurement
  that showed the fix was right was the terrain beside a plane of the same colour, in the same frame.
* **A port starts with the colour space.** Compatibility takes ALBEDO and EMISSION as sRGB and passes `source_color`
  undecoded. Every FellowEngine shader that works in linear light needs `FELLOW_COLOR_IN/OUT` there; a constant
  `ALBEDO = vec3(0.2)` draws 50 instead of 124.
* **A compute kernel is often a fragment pass.** Ripples, tracks and trampling all became full-screen passes into
  float textures: the same expressions, the per-group shared values from the CPU, `glGenerateMipmap` for the reductions.

## 5. Next

NEXT

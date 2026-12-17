# FellowEngine — milestone 454 report (the people's eyes: wet at last, and a cornea that reflects)

Status: **FINAL** (2026-12-17). Branch `fellow/geometry`. Decision 0612. The cloud container; no GPU. Showcase only.

## What

Close up, the showcase's eyes looked painted: no catchlight, a flat iris on a flat white.

**Found: decision 0385's wet eyes never applied.** The eyes' glTF material blends by alpha (the cornea's part of the
texture is transparent), as the hair's does. `FellowPerson._materials` sends every material that is not opaque to the
hair cards' branch before it reaches the eyes'. So from milestone 243 on, the eyes were drawn as hair: roughness 0.8,
no clear coat, no lids' occlusion, tinted with the hair's colour, and darker still under strand hair.

**The change (decision 0612):**

* The eyes are matched first, so `_wet_eyes` runs: a sharp clear coat, the lids' occlusion.
* The cornea, which `_wet_eyes` cuts away, is drawn as a next pass that only reflects (`fellow_cornea.gdshader`:
  premultiplied alpha, alpha 0, roughness 0.03, reflectance 0.025). It gives the catchlight, the sun's reflection on
  the bulge over the iris, and the sky's sheen.
* The eyeball's clear coat is masked off the irises (a 128 × 128 texture). Under the cornea it drew a second reflection,
  a horizon line across each recessed iris.
* `FellowPerson.eye_cornea` (on).

## Measurements

Four people's eyes at 0.38 m (lavapipe, 640 × 640), from milestone 453's script to this one:

| | pixels changed in the eye's crop | the cornea's catchlight |
|---|---:|---:|
| Amara | 4 817 of 18 000 | +237 levels |
| Rosa | 3 586 of 12 000 | +177 |
| Giulia | 3 420 of 17 100 | +208 |
| Aldo | 2 767 of 15 000 | +23 (his cornea faces away from the sun) |

The whites darken towards the lids, and the iris and pupil reflect the sky. Three of four eyes take a catchlight, one
or two pixels at the top of the iris at this distance.

The engine is unchanged; the suite draws no showcase.

## Next

* FellowHair3D's strands with the fibre model (they still look worse than the cards).
* The eyelashes alias into dark dots close up (cut at 0.45 without antialiasing).
* On the RTX when the GPU is free again: the exported showcase's first start with the people baked (milestone 451).

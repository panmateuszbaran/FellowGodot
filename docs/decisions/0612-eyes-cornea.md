# 0612 — the people's eyes: wet at last, and a cornea that reflects

Status: **KEEP** (showcase) · Branch `fellow/geometry` · Code: `showcase/scripts/fellow_person.gd`,
`showcase/shaders/fellow_cornea.gdshader` · Check: four people's eyes close up (0.38 m, 640 × 640) on lavapipe with
milestone 453's script, the eyes wet, and wet with the cornea.

## Problem

Close up, the showcase's eyes looked painted: no catchlight, no reflection, a flat iris on a flat white.

**Found: decision 0385's wet eyes never applied.** `FellowPerson._materials` picks a material's treatment by branches in
turn, and the hair cards' branch takes every material that is not opaque. MakeHuman's high-poly eye has a glTF material
that blends by alpha (its cornea's island is transparent in the texture), in all seven people's files (Rosa's in every
version since milestone 243). So from milestone 243 to 453 the eyes took the hair's branch: drawn with a depth pre-pass
and blended, roughness 0.8, specular 0.25, both sides, tinted with the person's hair colour, and darkened as "cards
under the strands" for people with strand hair. `_wet_eyes` (a sharp clear coat over a duller sclera, the lids'
occlusion, the cornea cut away) was never called.

**The cornea.** MakeHuman's eye is an eyeball with the iris recessed in it, and a shell over the iris for the cornea,
whose UVs lie in the texture's corner from 0.88 (the same in all seven people's meshes). `_wet_eyes` cuts that shell
away. A real eye's catchlight is the reflection of the sun or a lamp in the cornea's bulge, so there was none.

## Change

* **The eyes' branch first.** The high-poly and low-poly eyes are matched before the cards' branch, so they get
  `_wet_eyes`.
* **The cornea as a second pass that only reflects.** `_wet_eyes` gives the eye's material a `next_pass`,
  `fellow_cornea.gdshader`, drawn on the cornea's UV island only (`discard` elsewhere). It uses premultiplied alpha with
  alpha 0 and an albedo of 0, so it adds its reflections and leaves the iris under it as it is. Roughness 0.03 (a tear
  film), reflectance 0.025 at normal incidence (n = 1.376), `SPECULAR` 0.395. One `ShaderMaterial` serves every eye.
  The shader baker's hook (decision 0609) bakes next passes too.
* **The eyeball's coat off the irises.** With the cornea reflecting for the iris, the eyeball's clear coat under it gave
  each iris a second, misplaced reflection: a horizon line across the recessed iris. A 128 × 128 `clearcoat_texture`
  keeps the coat on the whites only, 0 within 0.115 of the irises' centres in UV. Those are (0.293, 0.702) and
  (0.707, 0.296), measured on the four eye colours' textures, all within 0.002.
* `FellowPerson.eye_cornea` (on) switches the cornea and the mask.

## Measurements

The eye's crop close up, the pixels changed by more than 4 levels from milestone 453's script to this one, and how much
the cornea alone adds at most over the eye wet without it (its catchlight):

| | eye's crop | pixels changed | mean luminance | the cornea's brightest addition |
|---|---:|---:|---:|---:|
| Amara | 200 × 90 | 4 817 | 47.7 → 47.2 | +237 |
| Rosa | 150 × 80 | 3 586 | 100.6 → 97.3 | +177 |
| Giulia | 190 × 90 | 3 420 | 128.2 → 125.8 | +208 |
| Aldo | 200 × 75 | 2 767 | 96.9 → 94.9 | +23 |

Each changes a fifth to a third of its eye's crop. The wet eyes' whites darken towards the lids (the occlusion texture),
and the iris and pupil take the sky's sheen. Three of the four take a catchlight, one or two pixels at the top of the
iris at this distance. Aldo's head turns his cornea away from the sun, so he takes only the sky's reflection, as a real
eye would. The mask removed the horizon line that the coat drew across each recessed iris: 424-1 889 pixels changed
between the cornea alone and the cornea with the mask.

Not measured: the crowd at its distances, where an eye is a few pixels. The eyes there lose the hair's tint, which they
had taken from milestone 243 on.

The engine is unchanged; the suite draws no showcase.

## Decision

KEEP.

Rejected:

* The cornea as its own mesh. A next pass draws the same skinned mesh, which the eyes' bones turn, with no copy.
* Refraction through the cornea: an earlier test drew the eyes black.
* Leaving the eyeball's coat over the irises. It drew a second reflection where a real eye has only the cornea's.

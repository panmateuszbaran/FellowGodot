# FellowEngine — milestone 446 report (skin's dual specular)

Status: **FINAL** (2026-12-16). Branch `fellow/geometry`. Decision 0604. The cloud container; no GPU.

## What

The owner asked when FellowEngine reaches AAA quality, and agreed to start with the people close up. A showcase person
(Aldo) rendered close up on lavapipe showed what reads as a game character first: a small, clipped, plastic highlight on
the forehead.

It came from the skin's "oil" (decision 0385, milestone 243), drawn as a clearcoat at roughness 0.5. Godot's clearcoat
is a car's lacquer: it maps its roughness into GGX alpha 0.001-0.1, so the oil was a near mirror.

AAA engines draw skin's specular as two ordinary lobes. Unreal's defaults are a lobe at 0.75 times the roughness with
85 % of the reflection and one at 1.3 times with 15 %.

**The change (decision 0604):** `BaseMaterial3D.dual_specular` (off) and the spatial built-in `DUAL_SPECULAR`, on all
three renderers:
* every light draws both lobes;
* the environment's reflections are read once, at the lobes' mean roughness.

The showcase's skin uses it in place of the clearcoat.

## Measurements

**Correctness.** A black sphere under one sun, nothing else lighting it. In linear light each pixel of the dual picture
over the single one must equal a ratio computed on the CPU from the sphere's geometry; across the sphere it runs from
0.66 to 2.76.

| renderer | median error | 95th percentile |
|---|---:|---:|
| Forward+ | 0.84 % | 2.52 % |
| Mobile | 1.27 % | 4.73 % |
| Compatibility | 0.87 % | 2.57 % |

The error is the pictures' 8-bit rounding. With both lobes at the material's roughness the picture is identical to one
lobe (Mobile: 8 pixels near black, from its half precision).

**The face** (the forehead's highlight, levels of 255 at distances in pixels from its peak):

| skin | clipped pixels | 0 | 4 | 8 | 12 | 16 |
|---|---:|---:|---:|---:|---:|---:|
| oil as a clearcoat | 108 | 255 | 254 | 241 | 233 | 229 |
| dual specular | 60 | 254 | 252 | 247 | 240 | 234 |

A clipped spot with a step at its edge becomes a broad sheen, and the nose no longer looks plastic.

**Cost** (not measured, no GPU here): one more GGX distribution per light for materials with it on; nothing more for the
environment.

**The suite**, in two parts of 94 and 35 minutes (one run of all of it had come within minutes of its two hours): 321 of
322 scenes identical to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation);
every release picture identical to the editor build's; no errors.

## Next

The same close-up shows two more giveaways:
* **The eyebrows** read as thin black strokes. Their cards are cut at alpha 0.45, and the smaller mip levels average the
  hairs' alpha under the cut. Mipmaps that keep an alpha-tested texture's coverage are an engine feature (Unity and
  Unreal have it) that would help eyelashes, hair cards and foliage at a distance too.
* **The skin's overall colour** is slightly waxy and orange, to be compared with the subsurface scattering's profile.

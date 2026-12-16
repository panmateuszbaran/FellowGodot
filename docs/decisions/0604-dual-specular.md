# 0604 — skin's dual specular

Status: **KEEP** (`BaseMaterial3D.dual_specular`, off; the showcase's skin uses it) · Branch `fellow/geometry` · Code:
`scene/resources/material.{h,cpp}`, `servers/rendering/shader_types.cpp`,
`servers/rendering/renderer_rd/shaders/scene_forward_lights_inc.glsl`,
`.../forward_clustered/scene_forward_clustered.glsl`, `.../forward_mobile/scene_forward_mobile.glsl`,
`drivers/gles3/shaders/scene.glsl`, the three renderers' shader setups, `showcase/scripts/fellow_person.gd` · Check: the
suite's `dual_specular` scene (base, `mobile`, `compatibility`); a sphere against a CPU prediction; a showcase person
close up.

## Problem

The owner asked when FellowEngine reaches AAA quality. The assessment after milestone 445 named the people close up as
the largest visible gap that can be judged without a GPU. A close-up of a showcase person (Aldo, lavapipe, a sun from
the front left and the sky) showed what read as a game character first: a small, clipped, plastic highlight on the
forehead.

Decision 0385 (milestone 243) gave the skin's oil a second, sharper lobe as a clearcoat: `clearcoat_roughness` 0.5 over
an oil map. Godot's clearcoat is a car's lacquer: its shader takes `mix(0.001, 0.1, clearcoat_roughness)` as the GGX
alpha, so 0.5 drew alpha 0.05 (about roughness 0.22), a near mirror. Without the clearcoat the hotspot goes, but so does
the skin's sheen.

AAA engines draw skin's specular as two ordinary lobes. Unreal Engine's subsurface profile has `roughness0` 0.75,
`roughness1` 1.3 and `lobe_mix` 0.85 by default: a lobe at 0.75 times the surface's roughness with 85 % of the
reflection, one at 1.3 times with 15 %.

## Change

* A new spatial shader built-in, `DUAL_SPECULAR` (vec3, fragment): x and y are the two lobes' roughness as multiples of
  `ROUGHNESS` (each capped at 1), z is the first lobe's share. Writing it turns the two lobes on, on all three
  renderers.
* `BaseMaterial3D`'s **Dual Specular** group writes it: `dual_specular` (off), `dual_specular_roughness_0` (0.75),
  `dual_specular_roughness_1` (1.3) and `dual_specular_mix` (0.85).
* **The lights** (Forward+'s and Mobile's shared light function, Compatibility's own) mix the two lobes' GGX
  distributions. Fresnel and visibility stay at the material's roughness. A sized light or the sun's disk draws each
  lobe as a sphere light (decisions 0453, 0455). Anisotropic materials and area lights keep one lobe.
* **The environment's reflections** (the sky, reflection probes, SDFGI, VoxelGI, screen reflections) and the
  environment BRDF are read once, at the lobes' mean roughness: 0.75 × 0.85 + 1.3 × 0.15 = 0.83 times the material's.
  Skin reflects little of its surroundings (f0 0.026 at `metallic_specular` 0.4), so there is no second lookup.
* The showcase's skin (`FellowPerson.skin_dual_specular`, on) uses Unreal's defaults in place of the clearcoat. Its
  roughness map by region (decision 0385) stays.

## Measurements

**The lobes, against a prediction.** A black dielectric sphere of roughness 0.4 under one sun, with no sky, ambient
light or reflections and linear tone mapping, so its picture is the direct specular alone. Dual specular changes only
the distribution term, so in linear light each pixel of the dual picture over the single one must be (0.85 D(0.3) + 0.15
D(0.52)) / D(0.4), from the sphere's geometry (llvmpipe, 512 × 512, pixels lit above 2 %):

| renderer | pixels | median error | 95th percentile | ratio measured (predicted) |
|---|---:|---:|---:|---|
| Forward+ | 6 070 | 0.84 % | 2.52 % | 0.66-2.76 (0.68-2.74) |
| Mobile | 5 718 | 1.27 % | 4.73 % | 0.64-2.76 (0.69-2.74) |
| Compatibility | 6 046 | 0.87 % | 2.57 % | 0.66-2.76 (0.68-2.74) |

The error is the 8-bit pictures' rounding. With both lobes at 1 times the roughness, the picture is identical to one
lobe on Forward+ and Compatibility. On Mobile 8 of 262 144 pixels differ, near black, by 0.002 in linear light: the
other shader variant's half precision. Mobile's own pictures are the same run to run.

**A person close up** (Aldo, 768 × 768, the forehead's highlight; levels of 255 at distances in pixels from its peak):

| skin | clipped pixels | 0 | 4 | 8 | 12 | 16 | 24 |
|---|---:|---:|---:|---:|---:|---:|---:|
| oil as a clearcoat (243-445) | 108 | 255 | 254 | 241 | 233 | 229 | 224 |
| no oil | 0 | 239 | 236 | 234 | 233 | 231 | 226 |
| dual specular | 60 | 254 | 252 | 247 | 240 | 234 | 225 |

The clearcoat drew a clipped spot with a step at its edge. Dual specular draws a broad lobe falling off over 16 pixels:
a sheen on the forehead, the nose no longer plastic.

**Cost.** Not measured: there is no GPU here. With it on, each light evaluates one more GGX distribution (two more for
a sized light); the environment costs nothing more. Off, the shaders are as before.

The suite, in two parts of 94 and 35 minutes: 321 of 322 scenes identical to their goldens (the new `dual_specular` in
three groups among them) and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every release
picture identical to the editor build's; no errors. Every other picture is unchanged: a material without dual specular
compiles as before.

## Decision

KEEP. A material feature, off by default; the showcase's skin uses it.

Rejected: Godot's clearcoat with a wider roughness range for the oil. A clearcoat is a layer over the surface: it
dims the base by its Fresnel term, which skin's oil does not do.

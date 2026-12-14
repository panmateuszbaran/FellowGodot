# FellowEngine — milestone 420 report (Compatibility's screen texture before tone mapping)

Status: **FINAL** (2026-12-13). Branch `fellow/geometry`. Decision 0578. The cloud container; no GPU.

## What

Milestone 419 left the water 5.9 levels from Forward+ on Compatibility, all of it in its screen-space reflections.
Compatibility's screen texture holds the picture as shown: tone-mapped and encoded in the draws. The other renderers'
holds the scene's light. What the water reflected from it, the far sky, went through the tone mapping twice.

**The change (decision 0578).** `rendering/fellow/shading/compatibility_hdr_screen` (off, start-up). After the copy of
the picture, a full-screen pass writes a half-float texture that materials read in its place:
* the picture decoded, its tone mapping undone and the exposure divided out;
* the five tone mappers each inverted: Reinhard, Filmic and ACES analytically, AgX's curve by pieces between its matrices'
  inverses;
* the result encoded again as sRGB, the space in which Compatibility takes a material's colours.

The pass was checked three ways:
* **Offline:** the inverses match the forward tone mappers within 1e-12 relative.
* **On the GPU:** an unshaded quad that shows the screen vanishes into the picture with every tone mapper, as on Forward+.
* **The luminance multiplier** stays in, because the shader compiler's screen reads divide it out. A first version
  divided it twice and blew out the reflections with glow on.

**StandardMaterial3D's refraction.** It scales the refracted colour, and its own albedo, by the glass's alpha. On
Compatibility that scaling happens in sRGB, an error the second tone mapping used to offset. With the option, its
generated code on Compatibility decodes, scales and sums in linear light and encodes again. Elsewhere it is unchanged.

## Measurements

Compatibility with every option against Forward+ (lavapipe):

| scene | stock's copy | **before tone mapping** |
|---|---:|---:|
| `water` | 5.94 | **0.44** |
| `refraction` (new) | 1.37 | **0.26** |
| an unshaded quad showing the screen, filmic | 7.74 | **0.29** |
| the same, ACES | 9.01 | **0.32** |

With glow the effects come after the draws, the copy is not tone-mapped, and the water stays at 1.29.

Together with milestone 419 the water goes from 6.8 to 0.44 levels; it was the largest gap on Compatibility outside GI.

**Cost:** not measured, no GPU. A full-screen pass in frames where a material reads the screen; a half-float texture.

**The suite:** 221 of 223 scenes (4 new: `refraction` in `base`, the `compatibility_hdr_screen` group's 3) identical to
their goldens and `gi_cover` 1 level off in 0.08 % of its pixels in `base` and 0.7 % in `sdfgi_gather` (SDFGI's known
variation; the release template's there too); the release template's other pictures identical to the editor build's; no
errors; 86 minutes.

## Next

* **GI on Compatibility**, the widest gap left (17-37 levels).
* **Compatibility's materials in linear light.** The renderer takes `ALBEDO` and `EMISSION` in sRGB and decodes them
  after the shader's code. Any arithmetic a material does on colours happens in sRGB: mixing, scaling, and texture
  filtering between texels. The sky's shaders got linear light in milestone 417; the scene's materials could too, under
  an option. Their colour uniforms would be linearized at upload and their `source_color` textures decoded where
  sampled.

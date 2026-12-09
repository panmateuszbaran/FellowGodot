# FellowEngine — milestone 367 report (the prototyping kit on Mobile and Compatibility)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0524 (the kit; a fix to decision 0521; a
diagnostic setting). The cloud container; no GPU.

## What

The kit's games are meant to be shared, and a web export runs on the Compatibility renderer (phones: Mobile). The
five examples had only been played headless and on Forward+. Played drawn on the other two:

* **Compatibility**: every play step passes, but the 3D examples washed out. Their presets light with SDFGI on
  Forward+; without it the whole sky lit every surface, and Compatibility's sky light is about twice Forward+'s. The
  kit's `environment()` now gives Mobile and Compatibility a dim fill of the sky's horizon colour instead.
* **Mobile**: three examples failed with "Updating buffers is forbidden during creation of a draw list". This was
  milestone 364's wind: the alpha pass, set up inside the opaque pass's draw list, rewrote the weather's block. The
  block is now written once at the scene's start.
* **Mobile on lavapipe**: the sun lit only per-vertex materials. A minimal scene shows the cause: the half-precision
  shaders lose the sun in materials with Burley diffuse, GGX specular and the sky's ambient light together. Full
  precision is right. It is not known whether a GPU does the same. `rendering/fellow/debug/mobile_full_precision`
  makes Mobile checkable on lavapipe.
* The arena's "a sound on V" step asserted `playing` of a 0.09 s sound in wall time (flaky on slow renderers): it
  counts the sounds now.

## Measured

The four 3D examples' screenshots, their mean brightness and blue cast:

| renderer | change | against Forward+ |
|---|---|---|
| Mobile (full precision) | 3-6 % darker, the blue cast gone | within 4 % and of its tint |
| Compatibility | 5-7 % darker, the blue cast gone | still 23-31 % brighter (its direct light) |
| Forward+ | none | the same within one level (run-to-run) |

## Checks

All five examples' play steps pass drawn on all three renderers. The regression suite's `meadow` on the three is
identical. The selftest passes 64 of 64. The settings' descriptions and `ProjectSettings.xml` are regenerated.

## Next

On the RTX: Mobile's half precision. Then trampling on Compatibility.

# FellowEngine — milestone 403 report (decals on Compatibility)

Status: **FINAL** (2026-12-11). Branch `fellow/geometry`. Decision 0560. The cloud container; no GPU.

## What

Stock's Compatibility renderer has no decals: a Decal node draws nothing on the web or on older phones.

`rendering/fellow/shading/compatibility_decals` (off, start-up) gives it decals, drawn as the Mobile renderer draws
them:
* **The storage** keeps decals and their instances.
* **The scene** pairs decals with the meshes they touch.
* **The textures** go into two arrays: albedo and emission decoded, normal and ORM as stored.
* **The view's 32 nearest decals** go into FellowEngine's block.
* **The shader** applies each mesh's 8: the albedo and its alpha, the normal map, ORM, emission, the fades, the normal
  fade and the cull mask.

## Checks

* **The new suite scene `decals`** (every kind of texture, fades, a sorting offset, a cull mask): Compatibility against
  Forward+ **3.7 → 0.7** levels mean.
* **`lights`**: 8.4 → 7.4 with its ground decal; with every Compatibility option on, 5.3 → 4.6.
* **At 16 texture units** the same pictures.
* **The whole suite:** 160 scenes (`decals` in `base`, `compatibility_decals` and `compatibility_decals_units` new), 159
  identical, `gi_cover` 1 level off in 0.18 % of its pixels (its known variation), the units group's pictures identical
  to `compatibility_decals`', no errors; every other Compatibility group unchanged (the option off: no decal); 30
  minutes.

## Next

* **Defaults (the owner's call).** Whether the seven Compatibility options should be on by default.
* **Cost.** What they cost on a phone and in a browser.
* **The water's waves on Compatibility.**

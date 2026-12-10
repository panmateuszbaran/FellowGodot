# FellowEngine — milestone 392 report (the terrain on a 16-unit device)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0549. The cloud container; no GPU.

## What

Milestone 390 found that FellowTerrain3D could not draw in a web browser or on a phone. Its one shared shader declared
22 samplers: four maps, and an albedo and a normal texture for each of nine layers, whether a layer had them or not.
Such a device has 16 texture units, some of them taken by the lighting. With 16 units the terrain drew as a flat grey
ground, and a real device would not link the shader.

On the Compatibility renderer the shader now declares only the textures the terrain's layers have. Before, a layer
without a texture read a constant through its flag; that constant is now written in, so nothing changes in the
picture. Each set of textures is its own shared shader, compiled once a session. A configuration warning appears where
the maps and textures make more than 12, which is what 16 units hold beside the lighting's. Forward+ and Mobile keep the
one shader.

## Checks

| Compatibility, 16 units against the driver's | before | after |
|---|---:|---:|
| `terrain` (four layers, two textured), levels mean | 10.997 | **0.000** |
| `impostors` (a flat terrain, one untextured layer) | 13.048 | **0.000** |

* The pictures with the driver's units did not change.
* New in the suite: `terrain` and `terrain_holes` on Compatibility. `impostors`, `terrain` and `terrain_holes` are now
  in `compatibility_units`, which must match `compatibility`'s pictures.
* The warning counts 18 textures for seven layers with both textures.
* The whole suite: 116 scenes (`compatibility/terrain`, `compatibility/terrain_holes` and three in `compatibility_units`
  new), 115 identical, `base/gi_cover` 1 level off in 0.08 % of its pixels, within its known tolerance; the ten scenes
  of `compatibility_units` equal to `compatibility`'s; 25 minutes.

## Next

* Layers in texture arrays, if a web project needs more than about eight layer textures.
* The ripples on Compatibility (a fragment pass).

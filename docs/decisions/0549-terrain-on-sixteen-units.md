# 0549 — the terrain on a 16-unit device (Compatibility)

Status: **KEEP** · Branch `fellow/geometry` · Code: `modules/fellow_world/fellow_terrain_3d.{h,cpp}`
(`_terrain_shader_code(..., p_sampled)`, `_sampled_layer_textures()`, a configuration warning) · Check: the
regression suite (`compatibility/terrain`, `compatibility/terrain_holes`, and `impostors`, `terrain`, `terrain_holes` in
`compatibility_units`, new)

## Problem

Decision 0547 found FellowTerrain3D's material too large for a web browser or a phone. One shader serves every terrain
(FellowSharedShaders). It declares and reads four maps (the heights, the normals, two splat maps) and, for each of the
nine layers, an albedo and a normal texture: 22 samplers whether a layer has its textures or not.

A fragment stage on WebGL 2 and most phones has 16 units, and stock's lighting takes some of them. With 16 units the
material's units ran into stock's, and the `terrain` scene drew a flat grey ground: 10.997 levels mean from its picture
with the driver's units (80 427 pixels more than 16 levels off). A real device would refuse to link the shader. The
terrain, its foliage and its impostors could not reach the web.

## Change

* **The textures it has.** On the Compatibility renderer the shader declares and reads only the layer textures the
  terrain has: `_sampled_layer_textures()` gives a mask, bit i for a layer's albedo and 16 + i for its normal map.
  A layer without a texture used to read `layer_flags`' constant in its place (`f.x > 0.5 ? textureGrad(...) :
  vec4(1.0)`, the flag 0), so the constant is now written in. The picture is the same.
* **One shader per mask.** FellowSharedShaders keys by code, so each mask is its own shader, compiled once a session.
  Forward+ and Mobile keep the one shader with every sampler.
* **A configuration warning** on Compatibility where the four maps, the hole map and the layers' textures make more
  than 12. Twelve is what 16 units hold beside the sky's radiance, the shadows, a reflection probe and the rain's
  shelter (decision 0548).

## Measurements

On llvmpipe, Compatibility with 16 texture units (decision 0547's emulation) against the driver's 32:

| scene | before | after |
|---|---:|---:|
| `terrain` (four layers, two with an albedo texture), levels mean | 10.997 | **0.000** |
| `impostors` (a flat terrain, one layer without textures), levels mean | 13.048 | **0.000** |

* **The pictures with the driver's units are unchanged.** `terrain` is identical to its picture before the change, and
  `compatibility/impostors` to its golden. The constant read where a texture was is the same value.
* **New in the suite:** `terrain` and `terrain_holes` in `compatibility`; `impostors`, `terrain` and `terrain_holes`
  in `compatibility_units`, which must equal `compatibility`'s pictures.
* **The warning** reports 18 textures for seven layers with an albedo and a normal texture each
  (`fellow_agent.py check`).
* **The whole suite:** 116 scenes (`compatibility/terrain`, `compatibility/terrain_holes` and three in
  `compatibility_units` new), 115 identical, `base/gi_cover` 1 level off in 0.08 % of its pixels, within its known
  tolerance; the ten scenes of `compatibility_units` equal to `compatibility`'s; 25 minutes.

## Decision

KEEP. A terrain whose layers are colours, or that has a few textured layers, now draws on the web as on the desktop.

Not done:
* **Layers in texture arrays.** Two samplers for all nine layers would need the layers' images resized to one size and
  format at run time (compressed textures decompressed). That is left until a project needs more than about eight
  layer textures on the web.
* **The virtual texture** (decision 0178) is compute, so Compatibility draws the layers as without it.

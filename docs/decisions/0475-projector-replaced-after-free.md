# 0475 — A light's projector or area texture replaced when only the light held the old one: no error (stock)

Status: **KEEP** (a fix; no change to any picture) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/storage_rd/light_storage.cpp` (`light_set_projector()`, `light_area_set_texture()`) ·
Check: a lavapipe script (below) against the build before; the regression suite

## Problem

Writing climb_look's lights for the RTX's costs (milestone 323: an IES profile on the osteria's chandelier, then a
SubViewport) printed `Parameter "t" is null` in `texture_remove_from_decal_atlas()`. `Light3D::set_projector()` lets go
of its old texture before it tells the server: when the light was the texture's last holder (a texture made where it
is set, `light.light_projector = FellowIESTexture.new()`, a script's `ImageTexture.create_from_image()`), the texture
is freed first — and freeing a texture takes it out of the decal atlas — so the server's removal finds nothing. The new
projector was still applied; the error came with every such replacement, in stock Godot too (the light storage's code
is stock's). `light_area_set_texture()` (an AreaLight3D's texture in the area light atlas) does the same. Stock's
`decal_set_texture()` already checks that the old texture still exists.

## Change

`light_set_projector()` and `light_area_set_texture()` take the old texture out of its atlas only when it still exists
(`owns_texture()`), as `decal_set_texture()` does.

## Measurements

Lavapipe, a spot light over a floor given three textures in turn, each made where it is set (red, green, blue), then an
AreaLight3D given two: the floor under the light red, green, blue, then red, green (the same colours as the build
before); the build before printed the error at each replacement (three times), this build none. climb_look's case
(an IES texture then a SubViewport on the chandelier): no error. The image regression suite with the release template:
70 of 70 as their goldens (`gi_cover` within its known one level).

## Decision

KEEP: a texture replaced on a light from a script no longer prints an engine error.

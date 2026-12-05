# 0477 — A screen's blurred mipmaps made with textures kept from frame to frame

Status: **KEEP, pending the RTX's timing** (under decision 0472's `rendering/fellow/area_light_atlas/dynamic_textures`,
on; the same pictures) · Branch `fellow/geometry` · Code: `storage_rd/texture_storage.{h,cpp}`
(`_area_light_atlas_make_mipmaps()` with an entry to keep its textures in, `_fellow_area_blur_free()`) · Check:
`benchmarks/tools/light_function/light_function.gd --light=area` on lavapipe against the build before; the new
`benchmarks/tools/light_function/screen_perf.gd`; the regression suite

## Problem

Decision 0472 copies an AreaLight3D's dynamic texture (a SubViewport's picture: a screen lighting the room) into the
area light atlas before each view's 3D render and makes its place's blurred mipmaps again with the atlas's own code —
stock's, written for an atlas made once: each time it creates a texture for every mipmap level, a view and a
framebuffer for the first, blurs through them (the blur's uniform sets made for the new textures) and frees them all.
A screen did that every frame: seven or eight textures made and freed a frame for each screen.

## Change

For a dynamic texture (the frame's copy), the blur textures and the first level's framebuffer are kept in the texture's
atlas entry and used again the next frame; they are freed when the atlas is made again (its places may move) or the
texture leaves it. The atlas's making (static textures, and every texture when it is made) as before.

## Measurements

Lavapipe, `light_function.gd --light=area` (a screen's SubViewport, and an AnimatedTexture, switching patterns at frame
60), frames 50, 61, 62, 80: the same pixels as the build before. `screen_perf.gd` (eight screens of 256 × 144 drawing
an animated canvas shader round a floor): the same video memory in use, steady over 300 frames. Its CPU times on
lavapipe (the cloud's two cores, shared with the CPU rasterizer's threads) varied more between runs (the area update
4.3-8.6 ms a frame, timed by sections, instrumentation not kept) than between the two ways: not a measure; the RTX's
is the one to read.

The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one level).

RTX: queued (job m325a: eight screens of 256 × 144 and sixteen of 512 × 288, m323a's build against this one).

## Decision

KEEP: less work a frame for the same pictures (nothing made and freed a frame); the RTX's timing to come.

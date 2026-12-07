# 0495 — A frame that presents nothing draws no viewport

Status: **KEEP** (on; presented frames exact) · Branch `fellow/geometry` · Setting
`rendering/fellow/frame/skip_unpresented_viewports` · Code: `main/main.cpp`,
`servers/rendering/rendering_server_default.{h,cpp}` · Check: `benchmarks/tools/lavapipe/render_loop_off.gd`, the image
regression suite

## Problem

Decision 0494's play test of `games/swietliki` disabled `RenderingServer.render_loop_enabled` between its screenshots,
so that only they would be drawn; it ran slower than drawing every frame (14 min 54 s against 7 min 35 s at 20 frames a
second), every frame drawn anyway. `Main::iteration` calls `RenderingServer::draw(false)` when nothing is to be
presented (the render loop disabled, every window minimized) but `RenderingDevice::has_pending_resources_for_processing()`
— set for the frames in flight each time an RD resource is freed, so that the frees are processed — and `draw(false)`
draws every viewport, the 3D scenes, particles and probes included, only not presenting them.

What freed a resource every frame was the game's HUD: its lantern bar, a `ProgressBar` whose value changes every frame,
with rounded `StyleBoxFlat`s. A rounded style box is drawn as a triangle array, a polygon whose vertex and index buffers
`RendererCanvasRenderRD` makes anew — freeing the old ones — at each redraw. Hidden, the frames with the render loop
disabled took 1-2 ms; a material changed every frame frees nothing. So a minimized game with such a bar (a health or
loading bar, any rounded panel that animates) keeps its full rendering cost every frame, and a script that disables the
render loop gets nothing from it.

## Change

`Main::iteration` draws a frame it does not present through `RenderingServerDefault::fellow_draw_unpresented()`: the
frame's steps as before — the scene and canvas updates, the RenderingDevice's frame begun and ended (which processes the
frees), `frame_pre_draw` and `frame_post_draw` — without updating GPU particles, rendering reflection probes or drawing
viewports (`_draw(..., p_viewports = false)`, passed through the render thread's command queue). A presented frame, and
`RenderingServer.force_draw(false)` (a script's own offscreen draw), draw as before. Off: stock's `draw(false)`.

## Measurements

lavapipe (2 vCPUs), the editor build, `games/swietliki` playing (its HUD's bar changing every frame), 30 frames each at
1280x720, `benchmarks/tools/lavapipe/render_loop_off.gd --call=_start`:

| a frame | stock (`--skip=false`) | this decision |
|---|---|---|
| drawn and presented | 1021 ms | 1036 ms |
| with `render_loop_enabled = false` | **990 ms** (drawn) | **38 ms** |

Stock's build before the change (the milestone 335 editor): 973 ms with the render loop disabled, 0.3-1.8 ms on the
title screen or with the bar hidden. The 38 ms left are the frame's updates and the RenderingDevice's frame on lavapipe.

* The image regression suite (presented frames) with the editor build and the release template: 71 of 71 as their
  goldens, the template's pictures as the editor's.

## Rejected

* Changing `RenderingServer::draw()`'s signature (a parameter for the viewports): bound to scripts, and
  `force_draw(false)` must keep drawing them. The main loop calls the default server directly (main.cpp makes it).
